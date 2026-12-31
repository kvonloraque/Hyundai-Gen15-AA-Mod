/* ---- dzwiek CarPlay (droga i formaty wyjsc jak w Android Auto, radio/service/audio103.c) ----
 * Wyjscie 0 slychac, gdy zrodlem radia jest muzyka Bluetooth (stereo). Wyjscie 1 to kanal nawigacji: radio naklada go na kazde zrodlo,
 * gdy LISA dostanie 0x8321/0x21 (oddanie: 0x22). Tryb A: muzyka na 0, komunikaty i rozmowy na 1. Tryb B: wszystko na 1.
 * Po Go Out oba wyjscia sa nieme. */
typedef struct {BYTE*data;DWORD len,rec,user,flags,loops;void*next;DWORD res;} WHDR;
typedef struct {WORD tag,ch;DWORD rate,avg;WORD align,bits,extra;} WFMT;
UINT waveOutOpen(HANDLE*,UINT,const WFMT*,DWORD,DWORD,DWORD);UINT waveOutPrepareHeader(HANDLE,WHDR*,UINT);UINT waveOutUnprepareHeader(HANDLE,WHDR*,UINT);UINT waveOutWrite(HANDLE,WHDR*,UINT);UINT waveOutReset(HANDLE);UINT waveOutClose(HANDLE);
UINT waveInOpen(HANDLE*,UINT,const WFMT*,DWORD,DWORD,DWORD);UINT waveInPrepareHeader(HANDLE,WHDR*,UINT);UINT waveInUnprepareHeader(HANDLE,WHDR*,UINT);UINT waveInAddBuffer(HANDLE,WHDR*,UINT);UINT waveInStart(HANDLE);UINT waveInStop(HANDLE);UINT waveInReset(HANDLE);UINT waveInClose(HANDLE);
HWND FindWindowW(const WCHAR*,const WCHAR*);BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);
#include "splot.h"
#define AU_N 32
#define AU_F 1024                                                 /* ramek w bloku: 23 ms przy 44,1 kHz */
#define AU_B 4096                                                 /* blok = jedna strona pamieci */
/* Pierwszy blok po otwarciu i po kazdej przerwie: cisza na 4 zwykle bloki w JEDNYM waveOutWrite. Sterownik radia rusza przy pierwszym zapisie i od razu napelnia
 * dwa bufory DMA po 1088 ramek; gdy danych jest na jeden (test version-test version: 1024 ramki), gra odtad na jednym buforze i na kazdym styku robi dziure ok. 40 us = trzask co 24,7 ms. */
#define AU_L 4
/* irate, ch: strumien z telefonu; rate, och: wyjscie; step, pi, pf: krok i miejsce czytania (24 bity ulamka); ppm: poprawka tempa, ai: jej czesc stala (1/4096),
 * qf: wygladzona dlugosc kolejki (1/4096 bloku); vol: glosnosc teraz (4096 = 1); cut: nastepna probka nie pasuje do poprzedniej; trim: wyrzucanie zaleglosci */
static struct {HANDLE h;DWORD dev,ch,och,irate,rate,step,pi,pf,rc,bad_t,next,fill,last,writes,drops,starts,errs,qmax,speech,trim,trims,cut,run_t,run_w;int ppm,ai,qf,vol,dcn;short hist[2*RS_T],end[2],dc[2];WHDR hdr[AU_N];} au[2];
static BYTE au_mem[(2*AU_N+1)*AU_B],au_zero[(AU_L+1)*AU_B];
#define CC_QUIET (((volatile DWORD*)cc)[29])                      /* NAVCTL.quiet: 1 = muzyka z telefonu plynie, ale od 3 s to sama cisza; ekran Dzwiek to mowi */
static DWORD loud_t;
static DWORD ses_live;                                           /* od kiedy ta sesja ma obraz; 0 = jeszcze nie */
static DWORD au_in,au_pk;                                       /* najglosniejsza probka muzyki od ostatniego wiersza raportu: z telefonu i na wyjsciu */
static DWORD au_mode,au_voice_on,au_voice_n,au_music;             /* au_mode: 0 = A, 1 = B, z menu startera; au_music: ostatni pakiet muzyki */
static BYTE*au_buf(DWORD a,DWORD k){return (BYTE*)(((DWORD)au_mem+AU_B-1)&~(AU_B-1))+(a*AU_N+k)*AU_B;}
static DWORD au_busy(DWORD a){DWORD i,n=0;for(i=0;i<AU_N;i++)if(au[a].hdr[i].flags&&!(au[a].hdr[i].flags&1))n+=au[a].hdr[i].user;return n;}      /* w blokach po AU_F */
static BOOL au_free(DWORD a){DWORD f=au[a].hdr[au[a].next].flags;return !f||(f&1);}
static void au_send(DWORD a,BYTE*p,DWORD n){                         /* n blokow po AU_F ramek w jednym zapisie */
 WHDR*w=&au[a].hdr[au[a].next];DWORD i;if(w->flags)waveOutUnprepareHeader(au[a].h,w,sizeof(*w));
 for(i=0;i<sizeof(*w);i++)((BYTE*)w)[i]=0;
 w->data=p;w->len=n*AU_F*2*au[a].och;w->user=n;
 if(waveOutPrepareHeader(au[a].h,w,sizeof(*w))||waveOutWrite(au[a].h,w,sizeof(*w))){au[a].errs++;w->flags=0;return;}
 au[a].writes++;au[a].next=(au[a].next+1)%AU_N;
}
static void au_put(DWORD a){au[a].fill=0;au_send(a,au_buf(a,au[a].next),1);}
static void au_close(DWORD a){DWORD i;if(!au[a].h)return;waveOutReset(au[a].h);for(i=0;i<AU_N;i++){if(au[a].hdr[i].flags)waveOutUnprepareHeader(au[a].h,&au[a].hdr[i],sizeof(WHDR));au[a].hdr[i].flags=0;}waveOutClose(au[a].h);au[a].h=0;au[a].fill=0;}
static void au_voice(DWORD on){HWND l;if(au_voice_on==on)return;l=FindWindowW(L"LISA",0);if(l)PostMessageW(l,0x8321,on?0x21:0x22,0);au_voice_on=on;au_voice_n+=on;}
/* a * b / c bez 64-bitowego dzielenia */
static DWORD muldiv(DWORD a,DWORD b,DWORD c){unsigned long long m=(unsigned long long)a*b;DWORD hi=(DWORD)(m>>32),lo=(DWORD)m,q=0,i;for(i=0;i<32;i++){DWORD t=hi>>31;hi=hi<<1|lo>>31;lo<<=1;q<<=1;if(t||hi>=c){hi-=c;q|=1;}}return q;}
/* Wyjscie 0 bierze zegar od pierwszego programu, ktory je otworzy, a jego ustawienie 48 kHz jest w radiu zle policzone (sterownik wavedev2_i2s: podzial liczony
 * dla innego zegara procesora). Dlatego zawsze 44,1 kHz, tak jak muzyka Bluetooth: bez drugiego, zgrubnego przeliczania w sterowniku. Wyjscie 1 ma uklad 48 kHz. */
static BOOL au_open(DWORD a,DWORD d,DWORD ch,DWORD irate){
 DWORD f[4][2],i;WFMT w;f[0][0]=d?48000:44100;f[0][1]=2;f[1][0]=irate;f[1][1]=ch;f[2][0]=44100;f[2][1]=1;f[3][0]=22050;f[3][1]=1;
 if(au[a].bad_t&&GetTickCount()-au[a].bad_t<3000)return FALSE;
 for(i=0;i<4;i++){
  w.tag=1;w.ch=(WORD)f[i][1];w.rate=f[i][0];w.bits=16;w.align=(WORD)(2*f[i][1]);w.avg=f[i][0]*w.align;w.extra=0;au[a].h=0;au[a].rc=waveOutOpen(&au[a].h,d,&w,0,0,0);
  if(!au[a].rc&&au[a].h){au[a].dev=d;au[a].ch=ch;au[a].och=f[i][1];au[a].irate=irate;au[a].rate=f[i][0];au[a].next=au[a].fill=au[a].trim=au[a].bad_t=0;au[a].ai=au[a].ppm=0;au[a].vol=-1;
   at();s("dzwiek ");u(100+a);s(" (");u(irate);s(" Hz, kanalow ");u(ch);s(") -> wyjscie ");u(d);s(", ");u(f[i][0]);s(" Hz, kanalow ");u(f[i][1]);nl();return TRUE;}
  au[a].h=0;
 }
 au[a].bad_t=GetTickCount();at();s("dzwiek ");u(100+a);s(": wyjscie ");u(d);s(" nie przyjelo formatu, blad ");u(au[a].rc);nl();return FALSE;
}
/* Tempo idzie za dlugoscia kolejki: zegar radia rozni sie od telefonu o ok. 0,3 %. Zmienia sie bardzo wolno (stala czasowa 15 s), zeby nie bylo slychac plywania.
 * test version-test version liczyly probki posrednie po prostej i zmienialy tempo skokami co pakiet: wysokie tony drgaly wtedy ok. 110 razy na sekunde. */
static void au_tempo(DWORD a,DWORD t){
 int e=(int)au_busy(a)*4096,p;au[a].qf+=(e-au[a].qf)>>6;e=au[a].qf-(int)t*4096;
 au[a].ai+=(e*6)>>4;if(au[a].ai>6000*4096)au[a].ai=6000*4096;if(au[a].ai<-6000*4096)au[a].ai=-6000*4096;
 p=((e*6)>>4)+(au[a].ai>>12);au[a].ppm=p>8000?8000:p<-8000?-8000:p;
}
static DWORD au_base(DWORD a){DWORD b=muldiv(au[a].irate,1<<24,au[a].rate);return b+(DWORD)((int)(b>>12)*au[a].ppm/244);}      /* krok czytania z poprawka tempa */
static void au_out(DWORD a,const short*x,DWORD n,DWORD ch,DWORD t){
 static short w[2*(RS_T+4096)];DWORD i,k,och=au[a].och;int goal=4096;DWORD v=au[a].speech?cc->gain_voice:cc->gain;
 if(!a&&au[1].last&&GetTickCount()-au[1].last<600)goal=2048;                                                    /* komunikat: muzyka ciszej */
 if(v&&v!=101&&v<=201)goal=goal*(int)(v-1)/100;                                                               /* glosnosc z ekranu Dzwiek; 0 = bez zmian */
 if(au[a].vol<0)au[a].vol=goal;
 if(n>4096)n=4096;
 if(!a)for(k=0;k<ch*n;k+=7){DWORD p=(DWORD)(x[k]<0?-x[k]:x[k]);if(p>au_in)au_in=p;}
 for(k=0;k<ch*(RS_T-1);k++)w[k]=au[a].cut?x[k%ch]:au[a].hist[k];
 for(k=0;k<ch*n;k++)w[ch*(RS_T-1)+k]=x[k];
 i=au[a].cut?0:au[a].pi;
 while(i<n){
  int l=0,r=0;const short*r0=rs_c[au[a].pf>>18],*r1=r0+RS_T,*y=w+ch*i;int mu=(int)((au[a].pf>>3)&0x7fff);short*o;
  if(!au[a].fill&&!au_free(a)){au[a].drops++;au[a].cut=1;return;}
  if(ch==2)for(k=0;k<RS_T;k++,y+=2){int g=r0[k]+(((r1[k]-r0[k])*mu)>>15);l+=g*y[0];r+=g*y[1];}
  else{for(k=0;k<RS_T;k++)l+=(r0[k]+(((r1[k]-r0[k])*mu)>>15))*y[k];r=l;}
  l=(l+8192)>>14;r=(r+8192)>>14;
  if(au[a].vol!=goal){int d=goal-au[a].vol;au[a].vol+=d>8?8:d<-8?-8:d;}                                      /* bez skokow glosnosci */
  if(au[a].vol!=4096){l=l*au[a].vol>>12;r=r*au[a].vol>>12;}
  if(au[a].cut){au[a].cut=0;au[a].dc[0]=(short)((au[a].end[0]-l)/2);au[a].dc[1]=(short)((au[a].end[1]-r)/2);au[a].dcn=128;}      /* styk po przerwie: roznica wygasa przez 3 ms zamiast trzasku */
  if(au[a].dcn){l+=au[a].dc[0]*au[a].dcn>>6;r+=au[a].dc[1]*au[a].dcn>>6;au[a].dcn--;}
  if(l>32767)l=32767;if(l<-32768)l=-32768;if(r>32767)r=32767;if(r<-32768)r=-32768;
  au[a].end[0]=(short)l;au[a].end[1]=(short)r;
  o=(short*)au_buf(a,au[a].next)+au[a].fill*och;if(och==2){o[0]=(short)l;o[1]=(short)r;}else o[0]=(short)((l+r)/2);
  if(!a&&!(au[a].fill&7)){DWORD p=(DWORD)(l<0?-l:l);if(p>au_pk)au_pk=p;}
  if(++au[a].fill==AU_F){au_put(a);au_tempo(a,t);au[a].step=au_base(a);}
  au[a].pf+=au[a].step;i+=au[a].pf>>24;au[a].pf&=0xffffff;
 }
 au[a].pi=i-n;for(k=0;k<ch*(RS_T-1);k++)au[a].hist[k]=w[ch*n+k];
}
/* Kolejka trzyma zapas t blokow (muzyka ok. 420 ms, bo 190 w Android Auto rwalo dzwiek; rozmowa ok. 210 ms). Zaleglosc po przestoju: jedno wyrzucenie nadmiaru. */
static void au_turn(void){
 static __attribute__((aligned(4))) BYTE p[8196];DWORD a,k,i,q,d,t,hz,now=GetTickCount();int r;
 for(a=0;a<2;a++)while((r=T_AirAudio(a,p,sizeof(p)))>4){
  d=a||au_mode||p[1]?1:0;hz=(p[2]|(DWORD)p[3]<<8)*100;t=a||p[1]?9:18;if(au[a].h&&(au[a].ch!=p[0]||au[a].dev!=d||au[a].irate!=hz))au_close(a);
  au[a].speech=a||p[1];
  if(!au[a].speech){                                              /* starter: zaczela grac muzyka z telefonu (po co najmniej 1,5 s ciszy) */
   if(!au_music||now-au_music>1500){      /* "graj" od uzytkownika: dotkniecie obrazu albo, przy obrazie CarPlay na ekranie, start pozniej niz 10 s po polaczeniu (na iPhonie, z kierownicy; jak w Android Auto). Wczesniej telefon rusza sam. */
    cc->music_user=cc->want_visible&&(now-touch_last<6000||(ses_live&&now-ses_live>10000));cc->music_n++;loud_t=now;}
   {const short*x=(const short*)(p+4);for(k=0;k<(DWORD)(r-4)/2;k+=9)if(x[k]>8||x[k]<-8){loud_t=now;break;}CC_QUIET=now-loud_t>3000;}
   au_music=cc->music_t=now|1;}
  if(!au[a].speech&&cc->muted){if(au[a].h)au_close(a);continue;}                  /* na ekranie Dzwiek wybrano inne zrodlo; komunikaty i rozmowy slychac dalej */
  if(!au[a].h&&!au_open(a,d,p[0],hz))continue;
  if(d)au_voice(1);
  q=au_busy(a);if(q>au[a].qmax)au[a].qmax=q;
  if(!q){au[a].starts++;au[a].fill=au[a].pi=au[a].pf=0;au[a].end[0]=au[a].end[1]=0;au[a].cut=1;au[a].ppm=au[a].ai>>12;au[a].qf=(int)t*4096;au[a].step=au_base(a);
   au_send(a,(BYTE*)(((DWORD)au_zero+AU_B-1)&~(AU_B-1)),AU_L);
   for(k=AU_L;k<t&&au_free(a);k++){BYTE*b=au_buf(a,au[a].next);for(i=0;i<AU_B;i++)b[i]=0;au_put(a);}
   au[a].run_t=now;au[a].run_w=au[a].writes;}
  au[a].last=now;
  if(q>=t+10){if(!au[a].trim)au[a].trims++;au[a].trim=1;}else if(q<=t+1&&au[a].trim){au[a].trim=0;au[a].cut=1;au[a].qf=(int)q*4096;}
  if(au[a].trim){au[a].drops++;continue;}
  au_out(a,(const short*)(p+4),(DWORD)(r-4)/(2*p[0]),p[0],t);
 }
 if(au_voice_on){for(a=0,k=0;a<2;a++)if(au[a].h&&au[a].dev==1&&(now-au[a].last<1000||au_busy(a)))k=1;if(!k)au_voice(0);}
}
/* Ile ramek na sekunde naprawde bierze wyjscie (wg zegara radia), od poczatku grania; do raportu. */
static DWORD au_hz(DWORD a){DWORD ms=GetTickCount()-au[a].run_t,n=au[a].writes-au[a].run_w+(a?9:18),q=au_busy(a);return au[a].h&&ms>5000&&n>q?muldiv((n-q)*AU_F,1000,ms):0;}
/* Mikrofon radia: wejscie 1, w zapasie 0, 16 kHz mono (jak w Android Auto). Telefon mowi, ile Hz i probek w pakiecie chce; probki posrednie liniowo. */
#define MIC_N 12
#define MIC_B 640                                                 /* 20 ms */
static HANDLE mic_h;static WHDR mic_w[MIC_N];static BYTE mic_b[MIC_N][MIC_B];static DWORD mic_next,mic_n,mic_t,mic_peak,mic_on,mic_ph;static short mic_prev;
static void mic_add(DWORD k){DWORD i;for(i=0;i<sizeof(WHDR);i++)((BYTE*)&mic_w[k])[i]=0;mic_w[k].data=mic_b[k];mic_w[k].len=MIC_B;if(waveInPrepareHeader(mic_h,&mic_w[k],sizeof(WHDR))||waveInAddBuffer(mic_h,&mic_w[k],sizeof(WHDR)))mic_w[k].flags=0;}
static void mic_close(void){DWORD i;if(!mic_h)return;waveInStop(mic_h);waveInReset(mic_h);for(i=0;i<MIC_N;i++)if(mic_w[i].flags)waveInUnprepareHeader(mic_h,&mic_w[i],sizeof(WHDR));waveInClose(mic_h);mic_h=0;at();s("mikrofon zamkniety, pakietow razem ");u(mic_n);s(", najglosniej ");u(mic_peak);nl();}
static void mic_turn(void){
 static short o[700];DWORD i,n,want=as[S_AUDIO]?(DWORD)T_AirMic(0,0):0,rate=(want&0xffff)*100,fpp=want>>16,step;
 if(!want||!rate||!fpp||fpp>700){mic_close();return;}
 if(!mic_h){WFMT w;DWORD r=1,d;if(mic_t&&GetTickCount()-mic_t<3000)return;mic_t=GetTickCount();
  w.tag=1;w.ch=1;w.rate=16000;w.bits=16;w.align=2;w.avg=32000;w.extra=0;for(d=1;;d--){mic_h=0;r=waveInOpen(&mic_h,d,&w,0,0,0);if(!r&&mic_h)break;mic_h=0;if(!d)break;}
  at();s("mikrofon: wynik ");u(r);s(", wejscie ");u(d);s(", do telefonu ");u(rate);s(" Hz po ");u(fpp);nl();if(!mic_h)return;
  mic_next=mic_on=mic_ph=mic_peak=0;mic_prev=0;for(i=0;i<MIC_N;i++)mic_add(i);waveInStart(mic_h);}
 step=(16000UL<<16)/rate;
 while(mic_w[mic_next].flags&1){const short*x=(const short*)mic_b[mic_next];n=mic_w[mic_next].rec/2;
  for(i=0;i<n;i++){DWORD v=(DWORD)(x[i]<0?-x[i]:x[i]);if(v>mic_peak)mic_peak=v;}
  while(n&&(mic_ph>>16)<n){long a;i=mic_ph>>16;a=i?x[i-1]:mic_prev;a+=((x[i]-a)*(long)((mic_ph>>4)&0xfff))>>12;mic_ph+=step;if(mic_on>=fpp)mic_on=0;o[mic_on++]=(short)a;
   if(mic_on==fpp){mic_on=0;if(T_AirMic((const BYTE*)o,fpp*2)>0)mic_n++;}}
  if(n){mic_ph-=n<<16;mic_prev=x[n-1];}
  waveInUnprepareHeader(mic_h,&mic_w[mic_next],sizeof(WHDR));mic_add(mic_next);mic_next=(mic_next+1)%MIC_N;}
}
