/* CarPlay: iPhone po kablu na fabrycznym radiu: przejecie USB, parowanie, podpis ukladu MFi, start sesji CarPlay i obraz na ekranie.
 * HyundaiCarPlay.exe car - usluga uruchamiana przez starter radia (usluga.h). Bez "car": test diagnostyczny po Go Out,
 * 1_KOPIUJ.exe i 2_RAPORT.exe (ten sam plik) kopiuja programy do radia i raporty testu na pendrive.
 * TLS i serwer AirPlay (tls/cp_tls.c, tls/cp_air.c) sa wbudowane w program. Obraz (H.264 High) dekoduje HyundaiCPVideo.exe; fabryczny dekoder radia go nie przyjmuje.
 * Rejestry sa tylko czytane. Bez zmian trwalych w radiu poza folderem \Storage Card\HyundaiCP. Teksty ASCII. */
#include "windows.h"
#include "ui.h"
#include "../driver/cplink.h"
#include "live103.h"
#include "navctl.h"
#include "../driver/cplive.h"
HANDLE RegisterDevice(const WCHAR*,DWORD,const WCHAR*,DWORD);
BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);BOOL MoveFileW(const WCHAR*,const WCHAR*);BOOL DeleteFileW(const WCHAR*);BOOL CreateDirectoryW(const WCHAR*,void*);BOOL CopyFileW(const WCHAR*,const WCHAR*,BOOL);
BOOL SetWindowTextW(HWND,const WCHAR*);BOOL PeekMessageW(MSG*,HWND,UINT,UINT,UINT);LRESULT SendMessageW(HWND,UINT,WPARAM,LPARAM);
typedef struct {WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds;} SYSTEMTIME;BOOL SetSystemTime(const SYSTEMTIME*);
HANDLE CreateFontIndirectW(const void*);void Sleep(DWORD);HMODULE LoadLibraryW(const WCHAR*);
HANDLE CreateEventW(void*,BOOL,BOOL,const WCHAR*);BOOL SetThreadPriority(HANDLE,int);HANDLE OpenThread(DWORD,BOOL,DWORD);BOOL GetThreadTimes(HANDLE,DWORD*,DWORD*,DWORD*,DWORD*);DWORD GetIdleTime(void);void*memcpy(void*,const void*,unsigned);
#define DIR L"\\Storage Card\\HyundaiCP"
#define EXE DIR L"\\HyundaiCarPlay.exe"
#define DLL DIR L"\\HyundaiCPLink.dll"
#define VIDEO DIR L"\\HyundaiCPVideo.exe"
#define VIDEO_LOG DIR L"\\CPVideo32.txt"
typedef struct {LONG height,width,esc,orient,weight;BYTE it,un,st,cs,op,cp,q,pf;WCHAR face[32];} LOGFONT;

static HWND win;static HANDLE rep=INVALID_HANDLE_VALUE,dev=INVALID_HANDLE_VALUE;
static WCHAR screen[2048],repname[80];static char line[512];static DWORD ln,t0;
static CPL_INFO st;
static BOOL car,denied;static DWORD end_seen,start_seen;static NAVCTL cc_dummy,*cc=&cc_dummy;static DWORD rep_n;static void car_state(DWORD,DWORD);      /* usluga; rep_n = bajty w raporcie */
static BYTE io[sizeof(CPL_IO)+CPL_RXMAX],out[CPL_TXMAX+8],pkt[CPL_RXMAX*2];static DWORD plen;
static BYTE sample[1024];static DWORD sample_len;
static WORD mux_tx,mux_rx;static DWORD tcp_tx,tcp_rx;static WORD sport=0x4327,dport=62078;
static BYTE left[CPL_RXMAX];static DWORD nleft;

/* ---- tekst ---- */
static DWORD wlen(const WCHAR*s){DWORD n=0;while(s[n])n++;return n;}
static void wcat(WCHAR*d,const WCHAR*s){d+=wlen(d);while((*d++=*s++));}
static void wnum(WCHAR*d,DWORD v){WCHAR b[12];int i=11;b[11]=0;do{b[--i]=(WCHAR)('0'+v%10);v/=10;}while(v);wcat(d,b+i);}
static void pump(void){MSG m;while(PeekMessageW(&m,0,0,0,1))DispatchMessageW(&m);}
static void show(void){if(win){SetWindowTextW(win,screen);UpdateWindow(win);}pump();}
static void say(const WCHAR*s){if(wlen(screen)+wlen(s)<2040){wcat(screen,s);wcat(screen,L"\r\n");}show();}
static void s(const char*x){while(*x&&ln<sizeof(line)-3)line[ln++]=*x++;}
static void u(DWORD v){char b[12];int i=11;b[11]=0;do{b[--i]=(char)('0'+v%10);v/=10;}while(v);s(b+i);}
static void h(DWORD v){int i;s("0x");for(i=28;i>0&&!(v>>i);i-=4);for(;i>=0;i-=4)if(ln<sizeof(line)-3)line[ln++]="0123456789ABCDEF"[(v>>i)&15];}
static char big[16384];static DWORD bn;static BOOL lazy;              /* lazy: w czasie sesji raport zbiera sie w pamieci, zeby karta nie wstrzymywala sieci */
static void bflush(void){DWORD n;if(bn&&rep!=INVALID_HANDLE_VALUE)WriteFile(rep,big,bn,&n,0);bn=0;}
static void nl(void){DWORD n;if(car&&(rep_n+=ln+2)>400000){ln=0;return;}line[ln++]='\r';line[ln++]='\n';if(lazy){if(bn+ln>sizeof(big))bflush();for(n=0;n<ln;n++)big[bn++]=line[n];}else if(rep!=INVALID_HANDLE_VALUE){WriteFile(rep,line,ln,&n,0);FlushFileBuffers(rep);}ln=0;}
static void at(void){s("[");u(GetTickCount()-t0);s(" ms] ");}
static void kv(const char*k,DWORD v){s("  ");s(k);s("=");h(v);}
static void text(const char*x){at();s(x);nl();}
static void nap(DWORD ms){Sleep(ms);pump();}
#define THREAD ((HANDLE)0x41)                                    /* GetCurrentThread w Windows CE */
static HANDLE wake;                                              /* sygnal sterownika: skonczyl sie transfer */
static void rest(void){if(wake)WaitForSingleObject(wake,8);else Sleep(1);}      /* test version pytal sterownik 460 razy na sekunde i zabieral czas dekoderowi */

/* ---- sterownik ---- */
static BOOL ctl(DWORD code,void*in,DWORD nin,void*o,DWORD no,DWORD*ret){*ret=0;return DeviceIoControl(dev,code,in,nin,o,no,ret,0);}
static BOOL state(void){DWORD n;return ctl(CPL_STATE,0,0,&st,sizeof(st),&n)&&n==sizeof(st)&&st.magic==CPL_MAGIC;}
static DWORD iores(DWORD code,void*in,DWORD nin,DWORD*data){
 DWORD n;if(!ctl(code,in,nin,io,sizeof(io),&n)||n<sizeof(CPL_IO))return 99;
 if(data)*data=n-sizeof(CPL_IO);return ((CPL_IO*)io)->result;
}
/* Dane w out+4; dlugosc transferu zawsze podzielna przez 4 i nie przez 512 (zmierzona usterka OUT). */
static BOOL send(DWORD ch,DWORD len){
 DWORD i,r;*(DWORD*)out=ch;
 for(i=0;i<100;i++){r=iores(CPL_SEND,out,len+4,0);if(r!=IO_PENDING)break;nap(10);}
 if(r){at();s("SEND kanal ");u(ch);s(" blad ");u(r);nl();}
 return r==0;
}
static const BYTE*recv(DWORD ch,DWORD ms,DWORD*len){
 DWORD t=GetTickCount(),r;
 for(;;){
  r=iores(CPL_RECV,&ch,4,len);if(!r){return io+sizeof(CPL_IO);}
  if(r!=IO_PENDING||!ms||GetTickCount()-t>ms)return 0;
  nap(5);
 }
}
static BYTE ctl_val;                                             /* mlodszy bajt wValue nastepnego zadania EP0 */
static BOOL control(BYTE rt,BYTE rq,DWORD iface,const BYTE*d,DWORD n,DWORD*got){
 DWORD i,r;BYTE*b=out;b[0]=rt;b[1]=rq;b[2]=ctl_val;b[3]=0;ctl_val=0;b[4]=(BYTE)iface;b[5]=0;b[6]=(BYTE)n;b[7]=0;*got=0;
 if(rt==0x21)for(i=0;i<n;i++)b[8+i]=d[i];
 r=iores(CPL_CONTROL,b,rt==0x21?8+n:8,0);
 for(i=0;!r&&i<300;i++){r=iores(CPL_CTLREAD,0,0,got);if(r==IO_PENDING){r=0;nap(10);continue;}break;}
 at();s("EP0 ");h(rt);s(" ");h(rq);s(" if ");u(iface);s(": wynik ");u(r);s(" usb ");u(((CPL_IO*)io)->status);s(" bajtow ");u(((CPL_IO*)io)->actual);nl();
 return !r&&!((CPL_IO*)io)->status;
}

/* ---- usbmux v2 + TCP ---- */
static void p32(BYTE*b,DWORD v){b[0]=(BYTE)(v>>24);b[1]=(BYTE)(v>>16);b[2]=(BYTE)(v>>8);b[3]=(BYTE)v;}
static void p16(BYTE*b,DWORD v){b[0]=(BYTE)(v>>8);b[1]=(BYTE)v;}
static DWORD g32(const BYTE*b){return ((DWORD)b[0]<<24)|((DWORD)b[1]<<16)|((DWORD)b[2]<<8)|b[3];}
static DWORD g16(const BYTE*b){return ((DWORD)b[0]<<8)|b[1];}
static BOOL mux_send(DWORD proto,DWORD body){                   /* tresc od out+4+16 */
 BYTE*b=out+4;p32(b,proto);p32(b+4,16+body);p32(b+8,0xfeedfaceUL);
 if(proto==2){mux_tx=0;mux_rx=0xffff;}
 p16(b+12,mux_tx);p16(b+14,mux_rx);mux_tx++;return send(CH_MUX_OUT,16+body);
}
/* Jeden pakiet usbmux; moze przyjsc w kilku transferach. Zwraca dlugosc albo 0. */
static DWORD mux_recv(DWORD ms){
 DWORD n,i,want;const BYTE*d;plen=0;for(i=0;i<nleft;i++)pkt[plen++]=left[i];
 nleft=0;
 for(;;){
  if(plen>=8){
   want=g32(pkt+4);if(want<8||want>sizeof(pkt)){at();s("usbmux: zla dlugosc ");h(want);nl();plen=0;return 0;}
   if(plen>=want){for(i=want;i<plen;i++)left[nleft++]=pkt[i];
    if(want>=16&&g32(pkt)!=0)mux_rx=(WORD)g16(pkt+14);
    return want;}
  }
  d=recv(CH_MUX_IN,ms,&n);if(!d)return 0;
  if(plen+n>sizeof(pkt)){plen=0;return 0;}
  for(i=0;i<n;i++)pkt[plen++]=d[i];
 }
}
static BOOL tcp_send(BYTE flags,DWORD len){                     /* dane od out+4+36 */
 BYTE*t=out+20;DWORD i;for(i=0;i<20;i++)t[i]=0;
 p16(t,sport);p16(t+2,dport);p32(t+4,tcp_tx);p32(t+8,tcp_rx);t[12]=0x50;t[13]=flags;p16(t+14,0x0200);
 if(!mux_send(6,20+len))return FALSE;
 tcp_tx+=len+((flags&3)?1:0);return TRUE;
}
/* Odbiera segment naszego polaczenia; zwraca flagi TCP, dane w pkt+*off. */
static DWORD tcp_recv(DWORD ms,DWORD*off,DWORD*len){
 DWORD n,k,stray=0;
 for(k=0;k<8;k++){
  n=mux_recv(ms);if(!n)return 0;
  if(g32(pkt)==6&&n>=36&&g16(pkt+18)!=sport){if(k)k--;if(++stray>200)return 0;continue;}      /* resztki po zamknietym polaczeniu */
  if(g32(pkt)!=6||n<36){at();s("usbmux: inny pakiet, protokol ");u(g32(pkt));s(" dl ");u(n);nl();continue;}
  *off=16+((pkt[28]>>4)*4);if(*off>n)return 0;
  *len=n-*off;
  if(*len||(pkt[29]&3)){tcp_rx=g32(pkt+20)+*len+((pkt[29]&3)?1:0);}
  return 0x100|pkt[29];
 }
 return 0;
}
static const char xml1[]="<?xml version=\"1.0\" encoding=\"UTF-8\"?><!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
 "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\"><plist version=\"1.0\"><dict><key>Label</key><string>i40</string>";
static DWORD put(DWORD n,const char*x){while(*x)out[40+n++]=(BYTE)*x++;return n;}
/* Zadanie lockdown; odpowiedz (bez 4 B dlugosci) w sample. */
static BOOL lockdown(const char*key){
 DWORD n=4,off,len,f,want=0,got=0,i;
 n=put(n,xml1);if(key){n=put(n,"<key>Key</key><string>");n=put(n,key);n=put(n,"</string>");}
 n=put(n,"<key>Request</key><string>");n=put(n,key?"GetValue":"QueryType");n=put(n,"</string></dict></plist>");
 while((n&3)||!((36+n)&511))out[40+n++]=' ';                    /* spacje po plist sa dozwolone */
 p32(out+40,n-4);if(!tcp_send(0x10,n))return FALSE;
 for(;;){
  f=tcp_recv(3000,&off,&len);if(!f||(f&5))return FALSE;
  for(i=0;i<len;i++){if(got<4)want=(want<<8)|pkt[off+i];else if(got-4<sizeof(sample))sample[got-4]=pkt[off+i];got++;}
  if(len&&!tcp_send(0x10,0))return FALSE;
  if(got>=4&&want>sizeof(sample)){at();s("lockdown: dlugosc odpowiedzi ");h(want);nl();return FALSE;}
  if(got>=4&&got>=want+4){sample_len=want;return TRUE;}
 }
}

static BOOL tcp_open(void){
 DWORD off,len,f;sport++;tcp_tx=tcp_rx=0;if(!tcp_send(2,0))return FALSE;
 f=tcp_recv(3000,&off,&len);if((f&0x17)!=0x12){at();s("TCP ");u(dport);s(": flagi ");h(f&255);nl();return FALSE;}
 return tcp_send(0x10,0);
}
static BOOL test_mux(void){
 DWORD n,i,j;BYTE*b=out+4;nleft=0;dport=62078;                       /* po poprzedniej sesji zostaje tu port uslugi CarPlay, a nowy telefon go odrzuca (test version: drugie podlaczenie nigdy nie dzialalo) */
 for(i=0;i<3;i++){                                              /* VERSION ma krotki naglowek 8 B */
  p32(b,0);p32(b+4,20);p32(b+8,2);p32(b+12,0);p32(b+16,0);if(!send(CH_MUX_OUT,20))return FALSE;
  n=mux_recv(2000);for(j=0;n&&g32(pkt)!=0&&j<50;j++)n=mux_recv(500);      /* reszta po poprzednim polaczeniu */
  if(n)break;
 }
 at();s("usbmux VERSION: ");if(!n){s("brak odpowiedzi");nl();return FALSE;}
 s("protokol ");u(g32(pkt));s(" wersja ");u(n>=12?g32(pkt+8):0);s(".");u(n>=16?g32(pkt+12):0);nl();
 if(g32(pkt)!=0||n<16||g32(pkt+8)<2)return FALSE;
 out[20]=7;if(!mux_send(2,1))return FALSE;                      /* SETUP: 17 B, jak usbmuxd */
 return tcp_open();
}
/* ---- omijanie okna bledow (wynik test version): faza = (3 * impuls RTC / 128 + c) mod 1, blad gdy ok. 0,79-0,85 ---- */
static DWORD hmask[8],hc;static BOOL hok,hon;                   /* maski 0-3 odbior, 4-7 wysylka (zatrzymana wczesniej, bo odpowiedz przychodzi po kilku ms) */
#define TURN 12800                                              /* jeden okres dudnienia */
static DWORD hold_set(BOOL on){static const DWORD none[8];DWORD r=iores(CPL_HOLD,(void*)(on?hmask:none),32,0);hon=on&&!r;return r?0xffffffffUL:((CPL_IO*)io)->actual;}
static DWORD ring(DWORD a,DWORD b){DWORD d=(a+TURN-b)%TURN;return d>TURN/2?TURN-d:d;}
static void masks(void){
 DWORD k,ph;for(k=0;k<8;k++)hmask[k]=0;
 for(k=0;k<128;k++){ph=(300*k+hc)%TURN;if(ph>=9472&&ph<11264)hmask[k>>5]|=1UL<<(k&31);if(ph>=7936&&ph<11264)hmask[4+(k>>5)]|=1UL<<(k&31);}   /* 0,74-0,88 i 0,62-0,88 */
}
/* Stala c z kazdego zbocza RTC miedzy dwiema kolejnymi mikroramkami. */
static DWORD phases(const CPL_EDGE*e,DWORD m,DWORD*c,DWORD n,DWORD cap){
 DWORD i;for(i=0;i<m;i++)if(e[i].what==1&&n<cap){
  DWORD a=i,b=i,qa,qb,per,ph;while(a&&e[a].what)a--;
  while(b<m&&e[b].what)b++;
  if(e[a].what||b>=m||((e[b].value-e[a].value)&0x3fff)!=1)continue;
  qa=e[a].q0+(e[a].q1-e[a].q0)/2;qb=e[b].q0+(e[b].q1-e[b].q0)/2;per=qb-qa;if(per<40000||per>200000||e[i].q0-qa>per)continue;
  ph=(TURN-((e[a].value&7)*1600+(e[i].q0-qa)*1600/per))%TURN;c[n++]=(ph+TURN-(300*(e[i].value&127))%TURN)%TURN;
 }
 return n;
}
static BOOL hold_calc(void){
 static CPL_EDGE e[CPL_EDGES];DWORD c[16],n=0,k,i,j,m,near_,bytes;
 for(k=0;k<5;k++){if(iores(CPL_CAL,0,0,&bytes))return FALSE;m=bytes/sizeof(CPL_EDGE);for(i=0;i<m;i++)e[i]=((CPL_EDGE*)(io+sizeof(CPL_IO)))[i];n=phases(e,m,c,n,16);nap(7);}
 for(i=0,m=0;i<n;i++){for(j=0,near_=0;j<n;j++)near_+=ring(c[i],c[j])<130;if(near_>m){m=near_;hc=c[i];}}
 at();s("okno bledow: zboczy ");u(n);s(", zgodnych ");u(m);s(", stala ");u(hc);
 if(m<4||m*4<n*3){s(" - niepewne, bez omijania");nl();return FALSE;}
 masks();s(", maski");for(i=0;i<8;i++){s(" ");h(hmask[i]);}nl();
 return TRUE;
}
/* ---- programy radia ---- */
typedef struct {DWORD size,usage,pid,heap,module,threads,parent;LONG pri;DWORD flags;WCHAR name[MAX_PATH];DWORD base,key;} PROC;
/* ---- kto zajmuje procesor: czas kazdego watku w odcinku pomiaru; tylko odczyt ---- */
typedef struct {DWORD size,usage,tid,pid;LONG base,delta;DWORD flags,key,cur;} THR;
static struct {DWORD tid,tm;} tm0[256];static DWORD tm_n,tm_t,tm_idle;
static void cpu_use(BOOL show){
 static HMODULE m;static PROC p;static struct {DWORD pid;char name[20];} pn[40];static struct {DWORD tid,pid,pri,d;} top[12];THR t;HANDLE x,q;BOOL k;DWORD i,j,n=0,np=0,nt=0,tot=0,v,c[2],e[2],kt[2],ut[2],wall=GetTickCount(),idle=GetIdleTime();
 HANDLE(*snap)(DWORD,DWORD);BOOL(*pf)(HANDLE,PROC*);BOOL(*pnx)(HANDLE,PROC*);BOOL(*tf)(HANDLE,THR*);BOOL(*tn)(HANDLE,THR*);BOOL(*cl)(HANDLE);
 if(!m)m=LoadLibraryW(L"toolhelp.dll");
 if(!m)return;
 snap=(HANDLE(*)(DWORD,DWORD))GetProcAddressW(m,L"CreateToolhelp32Snapshot");pf=(BOOL(*)(HANDLE,PROC*))GetProcAddressW(m,L"Process32First");pnx=(BOOL(*)(HANDLE,PROC*))GetProcAddressW(m,L"Process32Next");
 tf=(BOOL(*)(HANDLE,THR*))GetProcAddressW(m,L"Thread32First");tn=(BOOL(*)(HANDLE,THR*))GetProcAddressW(m,L"Thread32Next");cl=(BOOL(*)(HANDLE))GetProcAddressW(m,L"CloseToolhelp32Snapshot");
 if(!snap||!pf||!pnx||!tf||!tn||!cl)return;
 x=snap(0x40000006UL,0);if(x==INVALID_HANDLE_VALUE)return;    /* procesy i watki, bez stert */
 if(show)for(p.size=sizeof(p),k=pf(x,&p);k&&np<40;p.size=sizeof(p),k=pnx(x,&p)){pn[np].pid=p.pid;for(i=0;i<19&&p.name[i]&&p.name[i]<127;i++)pn[np].name[i]=(char)p.name[i];pn[np++].name[i]=0;}
 for(t.size=sizeof(t),k=tf(x,&t);k&&n<256;t.size=sizeof(t),k=tn(x,&t)){
  q=OpenThread(0x1f03ff,FALSE,t.tid);if(!q)continue;
  k=GetThreadTimes(q,c,e,kt,ut);CloseHandle(q);if(!k)continue;
  v=((kt[0]>>13)|(kt[1]<<19))+((ut[0]>>13)|(ut[1]<<19));n++;                   /* jednostka 0,8192 ms */
  if(!show){tm0[n-1].tid=t.tid;tm0[n-1].tm=v;continue;}
  for(i=0;i<tm_n&&tm0[i].tid!=t.tid;i++){}
  if(i<tm_n)v-=tm0[i].tm;
  tot+=v;for(i=0;i<nt&&top[i].d>=v;i++){}
  if(!v||i==12)continue;
  if(nt<12)nt++;
  for(j=nt-1;j>i;j--)top[j]=top[j-1];
  top[i].tid=t.tid;top[i].pid=t.pid;top[i].pri=(DWORD)t.base;top[i].d=v;
 }
 cl(x);
 if(!show){tm_n=n;tm_t=wall;tm_idle=idle;return;}
 at();s("procesor przez ");u(wall-tm_t);s(" ms: bezczynny ");u(idle-tm_idle);s(" ms, watki ");u(n);s(" razem ");u(tot*512/625);s(" ms");nl();
 for(i=0;i<nt;i++){s("  ");for(j=0;j<np&&pn[j].pid!=top[i].pid;j++){}s(j<np?pn[j].name:"?");s(" watek ");h(top[i].tid);s(" priorytet ");u(top[i].pri);s(": ");u(top[i].d*512/625);s(" ms");nl();}
}
/* ---- biblioteka TLS ---- */
static void result(const WCHAR*name,BOOL ok);static void prompt(const WCHAR*a,DWORD sec);
static int (*T_KeyGen)(void),(*T_KeyLoad)(const BYTE*,DWORD),(*T_KeySave)(BYTE*,DWORD),(*T_Random)(BYTE*,DWORD),(*T_SetPhone)(const BYTE*,DWORD),(*T_Cert)(DWORD,BYTE*,DWORD),(*T_Open)(void),(*T_Close)(void),
 (*T_Feed)(const BYTE*,DWORD),(*T_Drain)(BYTE*,DWORD),(*T_Step)(void),(*T_Write)(const BYTE*,DWORD),(*T_Read)(BYTE*,DWORD),
 (*T_AirInit)(const BYTE*,DWORD),(*T_AirReset)(DWORD),(*T_AirSave)(BYTE*,DWORD),(*T_AirKey)(BYTE*,DWORD),(*T_AirCert)(const BYTE*,DWORD),(*T_AirRx)(const BYTE*,DWORD),(*T_AirHole)(DWORD),(*T_AirTx)(BYTE*,DWORD),(*T_AirTick)(DWORD),
 (*T_AirNeed)(BYTE*,DWORD),(*T_AirSigned)(const BYTE*,DWORD),(*T_AirVideo)(BYTE*,DWORD),(*T_AirTouch)(DWORD,DWORD,DWORD),(*T_AirKeyFrame)(void),(*T_AirMode)(DWORD,DWORD),(*T_AirAudio)(DWORD,BYTE*,DWORD),(*T_AirMic)(const BYTE*,DWORD),(*T_AirPing)(void),(*T_AirLog)(BYTE*,DWORD),(*T_AirStat)(BYTE*,DWORD),(*T_AirMac)(const BYTE*,DWORD),(*T_AirId)(DWORD,BYTE*,DWORD);
#define T_WANT (-0x6900)
static void hexneg(int v){if(v<0){s("-");h((DWORD)-v);}else u((DWORD)v);}
/* Tozsamosc radia dla CarPlay zostaje w folderze testu, zeby kolejne proby nie dodawaly w telefonie nastepnych aut. Do raportu nie trafia. */
#define IDENT DIR L"\\tozsamosc.bin"
static int air_init(void){
 static BYTE b[256];HANDLE x;DWORD n=0,t=GetTickCount();int r;x=CreateFileW(IDENT,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(x!=INVALID_HANDLE_VALUE){if(!ReadFile(x,b,sizeof(b),&n,0))n=0;CloseHandle(x);}
 r=T_AirInit(b,n);at();s("tozsamosc CarPlay: ");s(n?"z poprzedniej proby":"nowa");s(", wynik ");hexneg(r);s(", ");u(GetTickCount()-t);s(" ms");nl();return r;
}
static void air_save(void){static BYTE b[256];DWORD n;int k=T_AirSave(b,sizeof(b));HANDLE x;if(k<=0)return;x=CreateFileW(IDENT,GENERIC_WRITE,0,0,2,FILE_ATTRIBUTE_NORMAL,0);if(x!=INVALID_HANDLE_VALUE){WriteFile(x,b,(DWORD)k,&n,0);CloseHandle(x);}}
/* Zapamietane parowanie (tylko usluga): klucz radia i do 4 zaufanych telefonow. Plik zostaje na karcie radia; nie kopiujemy go i nie opisujemy w raporcie. */
#define TRUSTED DIR L"\\para.bin"
#define TRUSTED_NEW DIR L"\\para.new"
static struct {char id[4];DWORD sum,klen,n;BYTE key[1400];struct {char pub[1000],host[40],buid[40];} t[4];} pk;
static DWORD pk_sum(void){const BYTE*b=(const BYTE*)&pk;DWORD i,f=0x811c9dc5UL;for(i=8;i<sizeof(pk);i++)f=(f^b[i])*0x01000193UL;return f;}
static void pk_save(void){
 HANDLE x;DWORD n=0;BOOL ok;pk.id[0]='C';pk.id[1]='P';pk.id[2]='P';pk.id[3]='1';pk.sum=pk_sum();
 x=CreateFileW(TRUSTED_NEW,GENERIC_WRITE,0,0,2,FILE_ATTRIBUTE_NORMAL,0);ok=x!=INVALID_HANDLE_VALUE&&WriteFile(x,&pk,sizeof(pk),&n,0)&&n==sizeof(pk);
 if(x!=INVALID_HANDLE_VALUE){FlushFileBuffers(x);CloseHandle(x);}
 if(ok){DeleteFileW(TRUSTED);ok=MoveFileW(TRUSTED_NEW,TRUSTED);}                    /* przerwa w zasilaniu: najwyzej jeszcze jedno Zaufaj */
 at();s("zapamietane telefony: ");u(pk.n);s(ok?", zapisane":", BLAD zapisu");nl();
}
static BOOL pk_load(void){
 HANDLE x=CreateFileW(TRUSTED,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n=0,i;int r=-1;
 if(x!=INVALID_HANDLE_VALUE){if(!ReadFile(x,&pk,sizeof(pk),&n,0))n=0;CloseHandle(x);}
 if(n==sizeof(pk)&&pk.id[0]=='C'&&pk.id[3]=='1'&&pk.klen<=sizeof(pk.key)&&pk.n<=4&&pk.sum==pk_sum())r=T_KeyLoad(pk.key,pk.klen);
 if(r){for(i=0;i<sizeof(pk);i++)((BYTE*)&pk)[i]=0;}
 at();s("zapamietany klucz: ");s(r?"brak albo uszkodzony":"wczytany");s(", telefonow ");u(pk.n);nl();return !r;
}
/* Przygotowuje biblioteke i tworzy klucz, zanim telefon zostanie podlaczony. */
static BOOL tls_load(void){
 DWORD t=GetTickCount();int r;
/* Biblioteka TLS i AirPlay jest wbudowana w program. Jako osobna DLL (4,1 MB) zajmowala adresy wspolne dla wszystkich programow radia i dekoder
 * Android Auto (staly adres 0x41A20000, bez relokacji) ladowal sie gdzie indziej: czarny ekran w kazdej probie z wersji testowej. */
#define F(n) do{extern void CPT_##n(void);*(void**)&T_##n=(void*)CPT_##n;}while(0)
 F(KeyGen);F(KeyLoad);F(KeySave);F(Random);F(SetPhone);F(Cert);F(Open);F(Close);F(Feed);F(Drain);F(Step);F(Write);F(Read);
 F(AirInit);F(AirReset);F(AirSave);F(AirKey);F(AirCert);F(AirHole);F(AirRx);F(AirTx);F(AirTick);F(AirNeed);F(AirSigned);F(AirVideo);F(AirTouch);F(AirKeyFrame);F(AirMode);F(AirAudio);F(AirMic);F(AirPing);F(AirLog);F(AirStat);F(AirMac);F(AirId);
 if(!T_KeyGen||!T_KeyLoad||!T_KeySave||!T_Random||!T_SetPhone||!T_Cert||!T_Open||!T_Close||!T_Feed||!T_Drain||!T_Step||!T_Write||!T_Read||!T_AirInit||!T_AirMac||!T_AirId||!T_AirStat||!T_AirVideo||!T_AirTx||!T_AirHole){text("biblioteka TLS: brak funkcji");result(L"klucz do parowania",FALSE);return FALSE;}
 if(car&&pk_load()){r=air_init();result(L"klucze do parowania",!r);return !r;}
 text("tworzenie klucza");prompt(L"Tworze klucz, to moze potrwac minute. Telefon jeszcze odlaczony. ",0);
 r=T_KeyGen();at();s("klucz: wynik ");hexneg(r);s(", czas ");u(GetTickCount()-t);s(" ms");nl();if(!r&&car){int k=T_KeySave(pk.key,sizeof(pk.key));if(k>0){pk.klen=(DWORD)k;pk_save();}}
 if(!r)r=air_init();
 result(L"klucze do parowania",!r);return !r;
}
/* Uklad MFi. op 0: certyfikat, op 1: podpis 20 B. Dane w io za naglowkiem, dlugosc w *n; zwraca 0 albo etap bledu. */
static DWORD mfi(DWORD op,const BYTE*challenge,DWORD*n){
 static BYTE q[24];DWORD i,r;*(DWORD*)q=op;for(i=0;op&&i<20;i++)q[4+i]=challenge[i];
 *n=0;r=iores(CPL_MFI,q,op?24:4,n);return r?100+r:((CPL_IO*)io)->status;
}

/* ---- strumien TCP, na zyczenie przez TLS ---- */
static BYTE sbuf[40000];static DWORD sbn;static BOOL sdead;
static BOOL stream_open(DWORD port){sbn=0;sdead=FALSE;dport=(WORD)port;return tcp_open();}
static void stream_close(void){tcp_send(4,0);sbn=0;sdead=TRUE;}
static BOOL stream_fill(DWORD ms){
 DWORD off,len=0,i,f=0,k;for(k=0;k<50&&!len;k++){f=tcp_recv(ms,&off,&len);if(!f)return FALSE;if(f&5)break;}     /* same potwierdzenia pomijamy */
 if(sbn+len>sizeof(sbuf)){sdead=TRUE;return FALSE;}
 for(i=0;i<len;i++)sbuf[sbn++]=pkt[off+i];
 if(f&5)sdead=TRUE;
 if(len&&!sdead)tcp_send(0x10,0);
 return len!=0;
}
static DWORD stream_take(BYTE*p,DWORD n){DWORD i;if(n>sbn)n=sbn;for(i=0;i<n;i++)p[i]=sbuf[i];for(;i<sbn;i++)sbuf[i-n]=sbuf[i];sbn-=n;return n;}
static BOOL stream_write(const BYTE*p,DWORD n){
 DWORD i,k;while(n){
  k=n>2000?2000:n;if(!((36+k)&511))k-=4;
  for(i=0;i<k;i++)out[40+i]=p[i];
  if(!tcp_send(0x10,k))return FALSE;
  p+=k;n-=k;}
 return TRUE;
}
static BOOL tls_flush(void){static BYTE b[4096];int n;while((n=T_Drain(b,sizeof(b)))>0)if(!stream_write(b,(DWORD)n))return FALSE;return TRUE;}
static BOOL tls_more(DWORD ms){static BYTE b[4096];DWORD n;BOOL got=sbn||stream_fill(ms);while((n=stream_take(b,sizeof(b)))!=0)if(T_Feed(b,n)!=(int)n)return FALSE;return got;}
static BOOL tls_start(const char*what){
 int r=T_Open();DWORD t=GetTickCount();
 while(!r||r==T_WANT){
  r=T_Step();if(!tls_flush()){r=-1;break;}
  if(r!=T_WANT)break;
  if(!tls_more(5000)){at();s("TLS: telefon milczy");nl();break;}
 }
 at();s("TLS ");s(what);s(": wynik ");hexneg(r);s(r==-0x7f02?" (inny klucz telefonu!)":r?"":", klucz telefonu zgodny");s(", ");u(GetTickCount()-t);s(" ms");nl();return !r;
}
static int tls_err;
/* >0 bajty, 0 cisza, <0 koniec */
static int tls_read(BYTE*p,DWORD n,DWORD ms){
 int r;for(;;){r=T_Read(p,n);if(r>0)return r;
  if(r!=T_WANT){tls_err=r;return -1;}
  if(!tls_more(ms))return sdead?-1:0;}
}
/* Tekst zawsze w jednym rekordzie: iPhone zamknal sesje, gdy dostal go w kawalkach po 1 B (test version). Rekord ma 29 B narzutu,
 * wiec do dlugosci podzielnej przez 4 (usterka OUT) dopisujemy zera: iAP2 pomija je miedzy pakietami (sprawdzone na iPhonie).
 * Puste rekordy odpadaja, telefon zamyka po nich polaczenie. Zapytania lockdown wyrownuje juz ask(). */
static BOOL tls_write(const BYTE*p,DWORD n){
 static BYTE b[2412];DWORD i;
 if((n&3)!=3){if(n+3>sizeof(b))return FALSE;for(i=0;i<n;i++)b[i]=p[i];while((n&3)!=3)b[n++]=0;p=b;}
 return T_Write(p,n)==(int)n&&tls_flush();
}

/* ---- lockdown: zadania z parametrami ---- */
static BYTE mb[16384],rs[16384];static DWORD mn,rn;static BOOL secure;
static void ms(const char*x){while(*x&&mn<sizeof(mb)-8)mb[mn++]=(BYTE)*x++;}
static void mstr(const char*k,const char*v){ms("<key>");ms(k);ms("</key><string>");ms(v);ms("</string>");}
static void ask_new(const char*req){mn=4;ms(xml1);mstr("Request",req);}
static BOOL take(BYTE*p,DWORD n,DWORD wait){
 DWORD got=0;int r;while(got<n){
  if(secure){r=tls_read(p+got,n-got>4096?4096:n-got,wait);if(r<=0)return FALSE;got+=(DWORD)r;}
  else{r=(int)stream_take(p+got,n-got);got+=(DWORD)r;if(got<n&&!stream_fill(wait))return FALSE;}}
 return TRUE;
}
static BOOL ask(void){
 BYTE l[4];ms("</dict></plist>");while((mn&3)!=(secure?3UL:0UL))mb[mn++]=' ';       /* w TLS bez pustych rekordow */
 p32(mb,mn-4);if(!(secure?tls_write(mb,mn):stream_write(mb,mn)))return FALSE;
 if(!take(l,4,8000))return FALSE;
 rn=g32(l);if(!rn||rn>=sizeof(rs)){at();s("lockdown: dlugosc ");h(rn);nl();return FALSE;}
 if(!take(rs,rn,8000))return FALSE;
 rs[rn]=0;return TRUE;
}
static BOOL xml(const char*key,char*o,DWORD cap){
 DWORD i,k,n=0;o[0]=0;
 for(i=0;i+11<rn;i++){
  if(rs[i]!='<'||rs[i+1]!='k'||rs[i+4]!='>')continue;
  for(k=0;key[k]&&rs[i+5+k]==(BYTE)key[k];k++){}
  if(key[k]||rs[i+5+k]!='<')continue;
  i+=5+k+6;while(i<rn&&rs[i]!='<')i++;
  if(i+2<rn&&rs[i+1]=='t'){o[0]='1';o[1]=0;return TRUE;}          /* <true/> */
  while(i<rn&&rs[i]!='>')i++;
  for(i++;i<rn&&rs[i]!='<'&&n+1<cap;i++)if(rs[i]>32)o[n++]=(char)rs[i];
  o[n]=0;return n!=0;
 }
 return FALSE;
}
static DWORD num(const char*x){DWORD v=0;while(*x>='0'&&*x<='9')v=v*10+(DWORD)(*x++-'0');return v;}
static BOOL eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}

/* ---- parowanie ---- */
static char hostid[40],buid[40],pem64[3][2600];static BOOL paired;                   /* eq, xml: wyzej */
static void uuid(char*o){static const char x[]="0123456789ABCDEF";BYTE r[16];DWORD i;T_Random(r,16);r[6]=(BYTE)((r[6]&15)|0x40);r[8]=(BYTE)((r[8]&0x3f)|0x80);
 for(i=0;i<16;i++){if(i==4||i==6||i==8||i==10)*o++='-';*o++=x[r[i]>>4];*o++=x[r[i]&15];}*o=0;}
static void pair_record(void){
 static const char*const k[3]={"RootCertificate","HostCertificate","DeviceCertificate"};DWORD i;
 ms("<key>PairRecord</key><dict>");for(i=0;i<3;i++){ms("<key>");ms(k[i]);ms("</key><data>");ms(pem64[i]);ms("</data>");}
 mstr("HostID",hostid);mstr("SystemBUID",buid);ms("</dict>");
}
/* Klucz publiczny telefonu (wydaje go bez parowania) i certyfikaty dla niego; przy tym samym telefonie drugi raz bez liczenia. */
static char pubkey[1000];
static BOOL phone_key(void){
 static char v[4096];DWORD i;int r;secure=FALSE;if(!stream_open(62078))return FALSE;
 ask_new("GetValue");mstr("Key","DevicePublicKey");if(!ask()||!xml("Value",v,sizeof(v))){text("parowanie: brak klucza telefonu");return FALSE;}
 for(i=0;v[i];i++){}
 if(i>=sizeof(pubkey))return FALSE;
 if(eq(v,pubkey))return TRUE;
 pubkey[0]=0;r=T_SetPhone((BYTE*)v,i);for(i=0;!r&&i<3;i++){r=T_Cert(i,(BYTE*)pem64[i],sizeof(pem64[i])-1);if(r>0){pem64[i][r]=0;r=0;}}
 at();s("parowanie: certyfikaty ");hexneg(r);nl();if(r)return FALSE;
 for(i=0;(pubkey[i]=v[i])!=0;i++){}
 return TRUE;
}
static void copy_text(char*d,const char*x){while((*d++=*x++)!=0){}}
/* TRUE = ten telefon juz raz nam zaufal. */
static BOOL remembered(void){
 DWORD i;if(!pk.n||!phone_key())return FALSE;
 for(i=0;i<pk.n&&!eq(pk.t[i].pub,pubkey);i++){}
 stream_close();if(i==pk.n)return FALSE;
 copy_text(hostid,pk.t[i].host);copy_text(buid,pk.t[i].buid);paired=TRUE;text("telefon zapamietany, bez Zaufaj");return TRUE;
}
static void remember(void){                                     /* najnowszy pierwszy, najstarszy wypada */
 DWORD i,k;for(i=0;i<pk.n&&!eq(pk.t[i].pub,pubkey);i++){}
 if(i==pk.n){if(pk.n<4)pk.n++;else i=3;}
 for(k=i;k>0;k--)pk.t[k]=pk.t[k-1];
 copy_text(pk.t[0].pub,pubkey);copy_text(pk.t[0].host,hostid);copy_text(pk.t[0].buid,buid);pk_save();
}
static BOOL pair(void){
 static char v[4096];DWORD i,t,last=0xffffffffUL,sec;denied=FALSE;BOOL up;char seen=0;
 if(!phone_key())return FALSE;
 uuid(hostid);uuid(buid);up=TRUE;
 for(t=GetTickCount();(i=GetTickCount()-t)<120000||car;){      /* usluga czeka na Zaufaj, dopoki telefon jest podlaczony */
  if(!state()||st.phase!=PH_READY||cc->cmd_end!=end_seen)return FALSE;
  if(!up&&!(up=stream_open(62078))){nap(1000);continue;}
  ask_new("Pair");pair_record();mstr("ProtocolVersion","2");ms("<key>PairingOptions</key><dict><key>ExtendedPairingErrors</key><true/></dict>");
  if(!ask()){up=FALSE;continue;}
  if(!xml("Error",v,sizeof(v))){at();s("parowanie: przyjete po ");u(i);s(" ms");nl();paired=TRUE;stream_close();if(car)remember();return TRUE;}
  if(seen!=v[0]){seen=v[0];at();s("parowanie: ");v[60]=0;s(v);nl();}
  if(!eq(v,"PairingDialogResponsePending")&&!eq(v,"PasswordProtected")){denied=eq(v,"UserDeniedPairing");break;}
  car_state(CAR_PREPARE,eq(v,"PasswordProtected")?2:1);
  sec=(120000-i)/1000;if(sec!=last){last=sec;prompt(eq(v,"PasswordProtected")?L"ODBLOKUJ TELEFON. Czekam: ":L"NA TELEFONIE KLIKNIJ ZAUFAJ I WPISZ KOD. Czekam: ",sec);}
  nap(1000);
 }
 stream_close();return FALSE;
}
/* Telefon zapomina o radiu: klucz i tak ginie z programem. */

/* ---- iAP2 przez com.apple.carkit.service ---- */
static BYTE ib[8192];static DWORD ibn;static BYTE iseq,iack;static BOOL iap_live,iap_syn;static DWORD auth;       static DWORD avail;static BOOL avail_new,rejected;/* auth: 0 nic, 1 przyjety opis, 2 zadanie podpisu, 3 podpis wyslany, 4 odrzucony, 5 PRZYJETY */
static BOOL iap_packet(BYTE ctl_,BYTE ses,const BYTE*d,DWORD n){
 static BYTE b[2400];DWORD i,len=9+(n?n+1:0);BYTE c=0;if(len>sizeof(b))return FALSE;
 b[0]=0xff;b[1]=0x5a;p16(b+2,len);b[4]=ctl_;b[5]=iseq;b[6]=iack;b[7]=ses;for(i=0;i<8;i++)c=(BYTE)(c+b[i]);
 b[8]=(BYTE)(0-c);for(i=0,c=0;i<n;i++){b[9+i]=d[i];c=(BYTE)(c+d[i]);}
 if(n)b[9+n]=(BYTE)(0-c);
 return tls_write(b,len);
}
static BYTE im[2300];static DWORD imn;
static void msg_new(DWORD id){im[0]=im[1]=0x40;p16(im+4,id);imn=6;}
static void par(DWORD id,const void*d,DWORD n){DWORD i;if(imn+4+n>sizeof(im))return;p16(im+imn,4+n);p16(im+imn+2,id);for(i=0;i<n;i++)im[imn+4+i]=((const BYTE*)d)[i];imn+=4+n;}
static void pars(DWORD id,const char*x){DWORD n=0;while(x[n])n++;par(id,x,n+1);}
static BOOL msg_send(void){p16(im+2,imn);iseq++;return iap_packet(0x40,1,im,imn);}
/* Opis radia. Skladnik 16 pole 3: numer interfejsu; publiczne odbiorniki podaja usbmux, opis fabrycznego radia mowi o interfejsie sterujacym NCM.
 * plain = opis bez zasilania, przyjety przez iPhone'a w aucie. Program sam przechodzi dalej, gdy telefon opis odrzuci albo nie otworzy sesji. */
static BOOL by_ncm,plain;
static BOOL identify(void){
 static const BYTE tx[4]={0x43,0x01,0xae,0x03},rx[2]={0x43,0},zero_[2];static BYTE usb[]={0,6,0,0,0,1, 0,8,0,1,'U','S','B',0, 0,4,0,2, 0,5,0,3,4, 0,4,0,4};BYTE pw=(BYTE)(plain?0:2);DWORD un=plain?sizeof(usb)-4:sizeof(usb);
 usb[22]=(BYTE)(by_ncm?st.ncm_ctl[0]:st.mux_if);at();s("opis radia: interfejs ");u(usb[22]);s(plain?", bez zasilania":", z zasilaniem");nl();
 msg_new(0x1d01);pars(0,"Hyundai i40");pars(1,"GEN15");pars(2,"Hyundai");pars(3,"0001");pars(4,"0.1");pars(5,"1.0");par(6,tx,plain?2:4);par(7,rx,2);par(8,&pw,1);par(9,zero_,2);
 par(16,usb,un);pars(12,"en");pars(13,"en");return msg_send();
}
static void iap_message(const BYTE*m,DWORD n){
 static BYTE ch[20];DWORD id,i,k,x,r,t;const BYTE*d;
 if(n<6||m[0]!=0x40||m[1]!=0x40||g16(m+2)>n)return;
 n=g16(m+2);id=g16(m+4);at();s("iAP2 telefon: ");h(id);
 for(i=6;i+4<=n;i+=k){k=g16(m+i);if(k<4||i+k>n)break;s(" [");u(g16(m+i+2));s("] ");u(k-4);s(" B");if(k<=8&&k>4&&id!=0xaa02){s(" ");for(x=4,r=0;x<k;x++)r=r<<8|m[i+x];h(r);}}
 nl();
 if(id==0x1d00)identify();
 else if(id==0x1d02){if(!auth)auth=1;}
 else if(id==0x1d03){rejected=TRUE;text("iAP2: opis radia odrzucony");}
 else if(id==0xaa00){
  r=mfi(0,0,&k);if(r||k>1920){at();s("certyfikat: blad ");u(r);nl();return;}
  msg_new(0xaa01);par(0,io+sizeof(CPL_IO),k);at();s("certyfikat ukladu wyslany, ");u(k);s(" B: ");u(msg_send());nl();
 }else if(id==0xaa02){
  auth=2;d=m+6;k=n>=10?g16(d)-4:0;if(k!=20||g16(d+2)||10+k>n){at();s("wyzwanie o dlugosci ");u(k);s(", uklad podpisuje 20");nl();return;}
  for(i=0;i<20;i++)ch[i]=d[4+i];
  t=GetTickCount();r=mfi(1,ch,&k);at();s("podpis ukladu: wynik ");u(r);s(", ");u(k);s(" B, odczytow stanu ");u(((CPL_IO*)io)->actual);s(", ");u(GetTickCount()-t);s(" ms");nl();
  if(r||k!=128)return;
  msg_new(0xaa03);par(0,io+sizeof(CPL_IO),128);if(msg_send())auth=3;
 }else if(id==0x4300){avail=1;avail_new=TRUE;for(i=6;i+4<=n;i+=k){k=g16(m+i);if(k<4||i+k>n)break;if(!g16(m+i+2)){at();s("CarPlay po kablu:");for(x=i+4;x+4<=i+k;x+=r){r=g16(m+x);if(r<4||x+r>i+k)break;s(" pole ");u(g16(m+x+2));s(r==5?" = ":" bajtow ");u(r==5?m[x+4]:r-4);}nl();}}
 }else if(id==0xaa04){auth=4;text("*** iPhone ODRZUCIL podpis radia ***");}
 else if(id==0xaa05){auth=5;text("*** iPhone PRZYJAL podpis radia ***");
  if(!plain){static const BYTE ma[2]={0x03,0xe8},one=1;msg_new(0xae03);par(0,ma,2);par(1,&one,1);at();s("zasilanie 1000 mA zgloszone: ");u(msg_send());nl();}}
}
/* CarPlayStartSession: adres radia, port, identyfikator, klucz publiczny, wersja. Postac wg headunit-toolkit (MIT). */
static BOOL start_session(void){
 static BYTE g[60],key[80],id[44];BYTE port[4]={0,0,0x1b,0x58};int n;if(!iap_live||T_AirKey(key,sizeof(key))!=64||(n=T_AirId(0,g+4,sizeof(g)-4))<=0||T_AirId(1,id,sizeof(id))!=17)return FALSE;
 p16(g,5+(DWORD)n);p16(g+2,0);avail_new=FALSE;
 msg_new(0x4301);par(0,g,5+(DWORD)n);par(2,port,4);pars(3,(char*)id);pars(4,(char*)key);pars(5,"320.14");return msg_send();
}
/* Odbiera, co przyszlo, i odpowiada. */
static void iap_poll(DWORD wait){
 int r;DWORD i,n;BYTE c;
 if(sizeof(ib)-ibn<2048)ibn=0;
 r=tls_read(ib+ibn,sizeof(ib)-ibn>4096?4096:sizeof(ib)-ibn,wait);if(!iap_live&&!iap_syn)return;
 if(r<0){iap_live=iap_syn=FALSE;at();s("iAP2: koniec polaczenia, TLS ");hexneg(tls_err);nl();return;}
 ibn+=(DWORD)r;
 for(;;){
  for(i=0;i+1<ibn&&(ib[i]!=0xff||ib[i+1]!=0x5a);i++){}
  if(i){for(n=i;n<ibn;n++)ib[n-i]=ib[n];ibn-=i;}
  if(ibn<9)return;
  for(i=0,c=0;i<9;i++)c=(BYTE)(c+ib[i]);
  n=g16(ib+2);if(c||n<9||n>sizeof(ib)-2100){ib[0]=0;continue;}
  if(ibn<n)return;
  for(i=9;i<n;i++)c=(BYTE)(c+ib[i]);
  if(!c){
   static BYTE m[8192];BYTE ct=ib[4],sq=ib[5],se=ib[7];DWORD len=n>9?n-10:0;for(i=0;i<len;i++)m[i]=ib[9+i];
   for(i=n;i<ibn;i++)ib[i-n]=ib[i];
   ibn-=n;
   if(ct&0x10){iap_live=iap_syn=FALSE;text("iAP2: telefon zerwal lacze");return;}
   if(ct&0x80){iack=sq;iap_packet(0x40,0,0,0);iap_live=TRUE;iap_syn=FALSE;at();s("iAP2: lacze zestawione, okno ");u(m[1]);s(", pakiet do ");u(g16(m+2));nl();}
   else if(len){BOOL dup=(BYTE)(sq-iack)!=1;if(!dup)iack=sq;iap_packet(0x40,0,0,0);if(!dup&&se==1)iap_message(m,len);}
   if(!iap_live&&!iap_syn)return;
  }else{for(i=n;i<ibn;i++)ib[i-n]=ib[i];ibn-=n;}
 }
}
/* Zegar radia z iPhone'a, tylko gdy uzytkownik wlaczyl "Czas z telefonu" w menu startera: lockdown podaje czas sesji z parowaniem (tego samego klucza
 * uzywa publiczne idevicedate). SetSystemTime dostaje UTC, strefa radia zostaje. Brak odpowiedzi: juz nie pytamy, a polaczenie idzie od nowa. */
static BOOL clock_skip;
static BOOL phone_clock(void){
 static char v[80];SYSTEMTIME t;DWORD sec,days,rem,z,era,doe,yoe,doy,mp;if(!cc->clock_mode||clock_skip)return TRUE;
 ask_new("GetValue");mstr("Key","TimeIntervalSince1970");if(!ask()){clock_skip=TRUE;text("czas z telefonu: brak odpowiedzi");return FALSE;}
 sec=xml("Value",v,sizeof(v))?num(v):0;at();s("czas z telefonu: ");u(sec);if(sec<0x6b2db200UL){s(", pominiety");nl();clock_skip=TRUE;return TRUE;}
 days=sec/86400;rem=sec%86400;z=days+719468;era=z/146097;doe=z-era*146097;yoe=(doe-doe/1460+doe/36524-doe/146096)/365;doy=doe-(365*yoe+yoe/4-yoe/100);mp=(5*doy+2)/153;
 t.wDay=(WORD)(doy-(153*mp+2)/5+1);t.wMonth=(WORD)(mp<10?mp+3:mp-9);t.wYear=(WORD)(yoe+era*400+(t.wMonth<=2));t.wDayOfWeek=(WORD)((days+4)%7);
 t.wHour=(WORD)(rem/3600);t.wMinute=(WORD)(rem/60%60);t.wSecond=(WORD)(rem%60);t.wMilliseconds=0;s(", zegar radia ustawiony: ");u((DWORD)SetSystemTime(&t));nl();return TRUE;
}
static BOOL service(void){
 static char v[80];DWORD port;secure=FALSE;
 if(!stream_open(62078))return FALSE;
 ask_new("StartSession");mstr("HostID",hostid);mstr("SystemBUID",buid);
 if(!ask()||xml("Error",v,sizeof(v))){at();s("StartSession: ");s(v[0]?v:"brak odpowiedzi");nl();return FALSE;}
 if(!xml("EnableSessionSSL",v,sizeof(v))||!tls_start("lockdown"))return FALSE;
 secure=TRUE;if(!phone_clock())return FALSE;
 ask_new("StartService");mstr("Service","com.apple.carkit.service");
 if(!ask()||!xml("Port",v,sizeof(v))){if(!xml("Error",v,sizeof(v)))v[0]=0;at();s("usluga CarPlay: ");s(v[0]?v:"brak odpowiedzi");s(" TLS ");hexneg(tls_err);nl();return FALSE;}
 port=num(v);if(!xml("EnableServiceSSL",v,sizeof(v))){text("usluga CarPlay bez TLS: przerwane");return FALSE;}
 T_Close();stream_close();secure=FALSE;
 if(!stream_open(port)||!tls_start("CarPlay"))return FALSE;
 secure=TRUE;return TRUE;
}
static BOOL iap_start(void){
 static const BYTE hello[6]={0xff,0x55,2,0,0xee,0x10},syn[13]={1,5,0x0f,0xa0,0x07,0xd0,0,22,30,3,1,0,2};BYTE b[6];DWORD i,t;
 if(!tls_write(hello,6)||!take(b,6,5000))return FALSE;
 for(i=0;i<6;i++)if(b[i]!=hello[i]){text("iAP2: inna odpowiedz na powitanie");return FALSE;}
 ibn=0;iseq=0x20;iack=0;auth=0;avail=0;avail_new=rejected=FALSE;iap_live=FALSE;iap_syn=TRUE;if(!iap_packet(0x80,0,syn,13))return FALSE;
 for(t=GetTickCount();iap_syn&&GetTickCount()-t<8000;)iap_poll(200);
 return iap_live;
}
/* Jedno polaczenie z usluga: 0 = brak lacza, inaczej auth. Odrzucony opis: nastepne polaczenie z innym. */
static DWORD talk(void){
 DWORD t;tls_err=0;if(!service()||!iap_start())return 0;
 for(t=GetTickCount();iap_live&&auth<4&&!rejected&&GetTickCount()-t<20000;)iap_poll(200);
 if(rejected){if(!plain)plain=TRUE;else by_ncm=!by_ncm;return 1;}
 return auth?auth:1;
}
static void hang_up(void){iap_live=iap_syn=FALSE;T_Close();stream_close();nap(500);}
/* Usterka IN moze zerwac TLS, wiec do 5 prob od nowa; parowanie zostaje. */
static BOOL carplay(void){
 DWORD i,t,best=0;BOOL up=FALSE,old;
 hok=hold_calc();if(!hok||hold_set(TRUE)==0xffffffffUL)text("parowanie bez omijania okna bledow");
 old=car&&remembered();
 if(!old&&!pair()){result(L"parowanie (ZAUFAJ na telefonie)",FALSE);hold_set(FALSE);return FALSE;}
 result(L"parowanie",TRUE);
 for(i=0;i<(best==2?2:7)&&best<4;i++){                          /* 2 = uklad nie podpisal: nie mecz go wiecej */
  at();s("usluga CarPlay, proba ");u(i+1);nl();prompt(L"Rozmowa z CarPlay w telefonie. Proba ",i+1);
  if(!state()||st.phase!=PH_READY)break;
  t=talk();if(t){up=TRUE;old=FALSE;if(auth>best)best=auth;}
  if(!t&&old&&i){old=FALSE;hang_up();text("zapamietane parowanie nie dziala, od nowa");if(!pair())break;hold_set(hok);i=0;continue;}
  car_state(CAR_CONNECTING,0);
  if(best<4)hang_up();
 }
 for(t=GetTickCount();iap_live&&best==5&&!avail&&GetTickCount()-t<5000;)iap_poll(200);              /* co telefon mowi po decyzji */
 auth=best;hold_set(FALSE);result(L"usluga CarPlay w telefonie",up);
 result(best==5?L"IPHONE PRZYJAL PODPIS RADIA":best==4?L"iPhone odrzucil podpis radia":best==3?L"podpis wyslany, brak decyzji telefonu":L"nie doszlo do podpisu",best==5);
 return best==5;
}

/* ---- kopiowanie ---- */
static BYTE ba[4096],bb[4096];
static BOOL same(const WCHAR*a,const WCHAR*b){
 HANDLE x=CreateFileW(a,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0),y=CreateFileW(b,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 BOOL ok=x!=INVALID_HANDLE_VALUE&&y!=INVALID_HANDLE_VALUE;DWORD n,m,i;
 while(ok){if(!ReadFile(x,ba,4096,&n,0)||!ReadFile(y,bb,4096,&m,0)||n!=m){ok=FALSE;break;}if(!n)break;for(i=0;i<n;i++)if(ba[i]!=bb[i])ok=FALSE;}
 if(x!=INVALID_HANDLE_VALUE)CloseHandle(x);
 if(y!=INVALID_HANDLE_VALUE)CloseHandle(y);
 return ok;
}
/* ---- NCM ---- */
static void le16(BYTE*b,DWORD v){b[0]=(BYTE)v;b[1]=(BYTE)(v>>8);}
static DWORD l16(const BYTE*b){return b[0]|((DWORD)b[1]<<8);}
/* Ramka w NTB16: 12 B naglowka, NDP 16 B na 12, ramka od 30 (przesuniecie 2, IP na granicy 4). Bez czekania. */
static DWORD ncm_send(DWORD ch,const BYTE*f,DWORD fl){
 static WORD seq;BYTE*b=out+4;DWORD i,total=30+fl;if(total+8>CPL_TXMAX)return IO_REFUSED;
 for(i=0;i<30;i++)b[i]=0;
 b[0]='N';b[1]='C';b[2]='M';b[3]='H';le16(b+4,12);le16(b+6,seq++);le16(b+10,12);b[12]='N';b[13]='C';b[14]='M';b[15]='0';le16(b+16,16);le16(b+20,30);le16(b+22,fl);
 for(i=0;i<fl;i++)b[30+i]=f[i];
 while((total&3)||!(total&511))b[total++]=0;
 le16(b+8,total);*(DWORD*)out=ch;i=iores(CPL_SEND,out,total+4,0);if(i)seq--;return i;
}

/* ---- mDNS: tylko rodzaje uslug. Nazwy urzadzen, adresy i wartosci TXT nie trafiaja do raportu. ---- */
static char svc[40][120];static DWORD nsvc,mdns;
static DWORD nput(char*o,DWORD k,const char*x){while(*x&&k<118)o[k++]=*x++;o[k]=0;return k;}
static BOOL label_is(const BYTE*a,DWORD n,const char*b){DWORD i;for(i=0;i<n;i++)if(!b[i]||(a[i]|32)!=(BYTE)b[i])return FALSE;return !b[n];}
/* Etykiety zaczynajace sie od '_' oraz local/arpa wprost, reszta jako '?'. Zwraca polozenie za nazwa, 0 = blad. */
static DWORD dns_name(const BYTE*m,DWORD n,DWORD p,char*o,DWORD*ko){
 DWORD k=*ko,end=0,hops=0,l,i;BOOL ok,first=TRUE;
 for(;;){
  if(p>=n)return 0;
  l=m[p];
  if(l>=0xc0){if(p+1>=n||++hops>16)return 0;if(!end)end=p+2;p=((l&63)<<8)|m[p+1];continue;}
  if(l>63||p+1+l>n)return 0;
  if(!l){*ko=k;return end?end:p+1;}
  if(!first)k=nput(o,k,".");
  first=FALSE;ok=m[p+1]=='_'||label_is(m+p+1,l,"local")||label_is(m+p+1,l,"arpa");
  for(i=0;ok&&i<l;i++)if(m[p+1+i]<=32||m[p+1+i]>=127)ok=FALSE;
  if(!ok)k=nput(o,k,"?");
  else{for(i=0;i<l&&k<118;i++)o[k++]=(char)m[p+1+i];o[k]=0;}
  p+=1+l;
 }
}
static void svc_note(const char*x){
 DWORD i,k;for(i=0;i<nsvc;i++){for(k=0;svc[i][k]&&svc[i][k]==x[k];k++){}if(svc[i][k]==x[k])return;}
 if(nsvc>=40)return;
 nput(svc[nsvc++],0,x);at();s("mDNS telefon ");s(x);nl();
}
static void mdns_parse(const BYTE*m,DWORD n){
 static char o[120];DWORD p=12,i,k,nq,nr,type,len,q,e;char num[8];
 if(n<12)return;
 mdns++;nq=g16(m+4);nr=g16(m+6)+g16(m+8)+g16(m+10);
 for(i=0;i<nq+nr&&i<60;i++){
  k=nput(o,0,i<nq?"pyta: ":"oglasza: ");p=dns_name(m,n,p,o,&k);if(!p||p+4>n)return;
  type=g16(m+p);p+=4;
  k=nput(o,k," typ ");e=7;num[7]=0;q=type;do{num[--e]=(char)('0'+q%10);q/=10;}while(q&&e);k=nput(o,k,num+e);
  if(i>=nq){
   if(p+6>n)return;
   len=g16(m+p+4);p+=6;if(p+len>n)return;
   if(type==12){k=nput(o,k," -> ");if(!dns_name(m,n,p,o,&k))return;}
   if(type==33&&len>=6){k=nput(o,k," port ");e=7;q=g16(m+p+4);do{num[--e]=(char)('0'+q%10);q/=10;}while(q&&e);k=nput(o,k,num+e);}
   if(type==16){k=nput(o,k," klucze");for(q=p;q<p+len;q+=1+m[q]){if(q+1+m[q]>p+len)break;k=nput(o,k," ");for(e=0;e<m[q]&&k<118;e++){BYTE c=m[q+1+e];if(c=='='||c<=32||c>=127)break;o[k++]=(char)c;}o[k]=0;}}
   p+=len;
  }
  svc_note(o);
 }
}
/* ---- odtwarzacz ---- */
static HANDLE map;static LIVE*live;static PROCESS_INFORMATION pl;static DWORD pl_kind,pl_t;      /* pl_kind: 0 nie dziala, 2 dziala, 3 konczy sie */
static BOOL hw_good;                                             /* odtwarzacz sprawdzil juz uklad graficzny (geometry 2): nastepny nie musi */
static BOOL pl_plain;                                            /* w menu wybrano zwykle rysowanie (small 2), bez ukladu graficznego */
static BOOL live_new(void){
 DWORD i;BYTE*b;if(!map)map=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(LIVE),CP_LIVE_NAME);
 if(map&&!live)live=(LIVE*)MapViewOfFile(map,LIVE_FILE_MAP_WRITE,0,0,0);
 if(!live)return FALSE;
 b=(BYTE*)live;for(i=0;i<sizeof(LIVE)-LIVE_VIDEO_BYTES;i++)b[i]=0;
 live->version=LIVE_VERSION;pl_plain=cc->picture==2;live->geometry=pl_plain?3:hw_good?4:1;live->size=sizeof(LIVE);live->diag_state=1;live->diag_beat=GetTickCount();live->magic=LIVE_MAGIC;return TRUE;
}
static BOOL player_start(DWORD kind){
 WCHAR cmd[8];BOOL ok;cmd[0]=0;wcat(cmd,L"live 1");if(!live_new())return FALSE;
 ok=CreateProcessW(VIDEO,cmd,0,0,FALSE,0,0,0,0,&pl);at();s("odtwarzacz: dekoder programowy, uruchomiony ");u(ok);nl();
 if(!ok)return FALSE;
 CloseHandle(pl.thread);pl_kind=kind;pl_t=GetTickCount();ShowWindow(win,0);return TRUE;
}
/* Dopisuje raport odtwarzacza (ASCII albo UTF-16) do naszego. */
static void merge(const WCHAR*name){
 static BYTE b[2048];DWORD n,i,tot=0;HANDLE x=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(x==INVALID_HANDLE_VALUE)return;
 text("raport odtwarzacza:");
 while(tot<60000&&ReadFile(x,b,sizeof(b),&n,0)&&n){tot+=n;for(i=0;i<n;i++)if(b[i]=='\n')nl();else if(b[i]>=32&&b[i]<127&&ln<400)line[ln++]=(char)b[i];}
 if(ln)nl();
 CloseHandle(x);
}
static DWORD v_shown,v_fed;

/* ---- sesja CarPlay ---- */
enum {S_PEER,S_PONG,S_SYN,S_PAIRED,S_VERIFIED,S_AUTH,S_SETUP,S_INFO,S_RECORD,S_EVENT,S_SCREEN,S_CONFIG,S_FRAMES,S_BADFRAMES,S_IDR,S_BYTES,S_BADSUM,S_OOO,S_RETX,S_CTRL,S_PROFILE,S_LEVEL,S_FEEDBACK,S_TOUCH,S_DROPAU,S_RXTCP,S_AUDIO,S_NEEDKEY,S_RESYNC,S_TEARDOWN,S_DELAY,S_APKT,S_ABAD,S_ALOST,S_UI,S_MIC,S_FIXED,S_COUNT};
static DWORD as[S_COUNT],best[S_COUNT],nin,nou,ncm_ntb,ncm_bad,ncm_frames,tx_n,tx_err,gap_max,loops;
static BYTE fbuf[1514];static DWORD fn;
static BYTE cap[12*1024*1024];static DWORD capn,cap_miss;           /* strumien H.264 do pliku obok raportu; zapis dopiero po sesji */
/* Czesci: A = sam obraz, B = nowa sesja z obrazem i dzwiekiem. W obu maxFPS 15 i wstrzymywanie telefonu oknem TCP (test version: to dzialalo najlepiej). */
static DWORD stage,dl_n,dl_sum,dl_max,dl_f;
static const BYTE*recv0(DWORD ch,DWORD*len){return iores(CPL_RECV,&ch,4,len)?0:io+sizeof(CPL_IO);}
static void kind(DWORD p,const BYTE*f,DWORD l);static BOOL calls_us(const BYTE*f,DWORD l);static DWORD pair_n[2];
static void ncm_in(DWORD p,const BYTE*b,DWORD n){
 DWORD ndp,i,o,l,k;
 if(n<28||g32(b)!=0x4e434d48UL||(ndp=l16(b+10))+16>n){ncm_bad++;return;}
 ncm_ntb++;
 for(i=ndp+8;i+4<=n&&i+4<=ndp+l16(b+ndp+4);i+=4){
  o=l16(b+i);l=l16(b+i+2);if(!o||!l)break;
  if(o+l>n||l<14){ncm_bad++;break;}
  ncm_frames++;pair_n[p]++;kind(p,b+o,l);k=g16(b+o+12);
  if(nin!=CH_NCM_IN+2*p){                                        /* druga para tylko nasluchuje, chyba ze telefon wola nas wlasnie tam */
   if(calls_us(b+o,l)&&!as[S_CTRL]){nin=CH_NCM_IN+2*p;nou=nin+1;fn=0;at();s("telefon laczy sie przez pare ");u(p);nl();}
   else if(!(k==0x86dd&&l>=74&&b[o+20]==17&&g16(b+o+56)==5353))continue;}
  if(k==0x86dd&&l>=74&&b[o+20]==17&&g16(b+o+56)==5353){DWORD ul=g16(b+o+58);if(ul>=8&&ul<=l-54)mdns_parse(b+o+62,ul-8);continue;}
  if(n&3)T_AirHole((n&~3UL)-o);                                  /* tu mogl zginac bajt; poza ramka nic nie znaczy */
  T_AirRx(b+o,l);
 }
}
/* Rodzaje ramek od telefonu na kazdej parze, kazdy raz; bez adresow. */
static DWORD seen[24],nseen,pair_n[2],ncm_bell;
static void kind(DWORD p,const BYTE*f,DWORD l){
 DWORD k=g16(f+12),i;if(k==0x86dd&&l>=58)k=0x10000000UL|((DWORD)f[20]<<16)|(f[20]==58?f[54]:g16(f+56));
 k|=p<<31;for(i=0;i<nseen;i++)if(seen[i]==k)return;
 if(nseen==24)return;
 seen[nseen++]=k;at();s("siec para ");u(p);if(k&0x10000000UL){s(": IPv6 protokol ");u((k>>16)&0xff);s((k&0xff0000UL)==0x3a0000UL?" ICMPv6 ":" port ");u(k&0xffff);}else{s(": inna ramka ");h(k&0xffff);}nl();
}
/* Telefon szuka radia (pytanie o sasiada) albo juz sie laczy: ta para jest wlasciwa. */
static BOOL calls_us(const BYTE*f,DWORD l){
 if(l<74||g16(f+12)!=0x86dd)return FALSE;
 if(f[20]==6)return g16(f+56)>=7000&&g16(f+56)<=7002;
 return f[20]==58&&f[54]==135&&l>=78&&st.mac_ok&&f[75]==st.mac[3]&&f[76]==st.mac[4]&&f[77]==st.mac[5];
}
/* Jeden obrot: odbior, zegar, wysylka, podpis, iAP2, dziennik. TRUE = cos sie dzialo. */
static BOOL net_turn(void){
 static DWORD iap_t,last;const BYTE*d;DWORD n,k,r,t=GetTickCount();BOOL busy=FALSE;static BYTE dg[20];static char l[400];
 loops++;if(last&&t-last>gap_max)gap_max=t-last;
 for(r=0;r<2;r++)if(st.ncm_open[r]==1)for(k=0;k<4&&(d=recv0(CH_NCM_IN+2*r,&n))!=0;k++){ncm_in(r,d,n);busy=TRUE;}
 if(st.ch[CH_NCM_INT].pipe&&(d=recv0(CH_NCM_INT,&n))!=0){if(ncm_bell++<8){at();s("NCM powiadomienie ");h(n>1?d[1]:0);s(" wartosc ");u(n>3?l16(d+2):0);s(" bajtow ");u(n);nl();}}
 T_AirTick(GetTickCount());
 for(k=0;k<8;k++){
  if(!fn){r=(DWORD)T_AirTx(fbuf,sizeof(fbuf));if((int)r<=0)break;fn=r;}
  r=ncm_send(nou,fbuf,fn);if(r==IO_PENDING)break;
  if(r)tx_err++;else tx_n++;
  fn=0;busy=TRUE;
 }
 if(T_AirNeed(dg,20)==20){DWORD q=GetTickCount();r=mfi(1,dg,&k);at();s("drugi podpis ukladu: wynik ");u(r);s(", ");u(k);s(" B, ");u(GetTickCount()-q);s(" ms");nl();T_AirSigned(io+sizeof(CPL_IO),r?0:k);busy=TRUE;}
 if(iap_live&&t-iap_t>=30){iap_t=t;iap_poll(0);}
 while((r=(DWORD)T_AirLog((BYTE*)l,sizeof(l)-1))!=0&&(int)r>0){l[r]=0;at();s("AirPlay: ");s(l);nl();}
 T_AirStat((BYTE*)as,sizeof(as));for(k=0;k<S_COUNT;k++)if(as[k]>best[k])best[k]=as[k];
 last=GetTickCount();return busy;
}
/* Sterownik moze byc chwile zajety: dopiero trzecia nieudana odpowiedz z rzedu to koniec. */
static BOOL alive(void){static DWORD f;if(!state())return ++f<3;f=0;return st.phase==PH_READY&&st.ch[nin].state!=CH_ERROR;}
static BOOL need_idr;static DWORD need_t,idr_t,key_n,behind,behind_max;
static DWORD lag(void){return live&&pl_kind==2?live->au_written-live->au_fed-live->reserved[4]:0;}      /* klatki czekajace na dekoder */
static BOOL ncm_open(DWORD p){
 static const BYTE size[4]={0,0x40,0,0},none[1]={0};DWORD n,i,r;const BYTE*d;
 at();s("NCM para ");u(p);nl();
 if(!st.ncm_ctl[p]||!control(0xa1,0x80,st.ncm_ctl[p],0,28,&n)||n!=28)return FALSE;
 d=io+sizeof(CPL_IO);at();s("NTB: IN max ");u(l16(d+4)|(l16(d+6)<<16));s(" OUT max ");u(l16(d+16)|(l16(d+18)<<16));s(" wyrownanie ");u(l16(d+24));nl();
 control(0x21,0x84,st.ncm_ctl[p],none,0,&n);control(0x21,0x86,st.ncm_ctl[p],size,4,&n);ctl_val=0x0e;control(0x21,0x43,st.ncm_ctl[p],none,0,&n);   /* ramki do nas, rozgloszeniowe i grupowe */
 r=iores(CPL_NCMOPEN,&p,4,0);for(i=0;!r&&i<200;i++){if(!state()||st.ncm_open[p])break;nap(10);}
 at();s("NCM alt 1: zadanie ");u(r);kv("otwarte",st.ncm_open[p]);kv("IN",st.ch[nin].open_rc);kv("OUT",st.ch[nou].open_rc);nl();return !r&&st.ncm_open[p]==1;
}
/* Odtwarzacz oddaje dotyk miedzy klatkami, wiec krotkie stukniecie daje nacisniecie i puszczenie naraz, a tego telefon nie zauwaza (test version w aucie).
 * Puszczenie czeka do 90 ms od nacisniecia, a nastepne nacisniecie 40 ms od puszczenia; kolejnosc bez zmian. */
static DWORD tap_n,tap_long,touch_last;
static void touch_turn(DWORD t){
 static LIVE_TOUCH q;static BOOL have,late;static DWORD down,up;
 for(;;){
  if(!have){if(!live_touch_get(live,&q))return;have=TRUE;late=FALSE;}
  if((q.action==1&&t-down<90)||(q.action==0&&t-up<40)){late=TRUE;return;}
  if(q.action==0){down=t;touch_last=t|1;tap_n++;}else if(q.action==1){up=t;if(late)tap_long++;}
  T_AirTouch(q.action,q.x,q.y);have=FALSE;
 }
}
#include "dzwiek.h"
static void progress(void){
 at();s("stan: krok");{static const DWORD k[]={S_SYN,S_PAIRED,S_VERIFIED,S_AUTH,S_SETUP,S_INFO,S_RECORD,S_EVENT,S_SCREEN};DWORD i;for(i=0;i<9;i++){s(i?"/":" ");u(as[k[i]]);}}
 s(" klatek ");u(as[S_FRAMES]);s(" zlych ");u(as[S_BADFRAMES]);s(" kluczowych ");u(as[S_IDR]);s(" odrzuconych ");u(as[S_DROPAU]);s(" KB ");u(as[S_BYTES]/1024);
 s(" | siec: NTB ");u(ncm_ntb);s(" zlych sum ");u(as[S_BADSUM]);s(" naprawionych ");u(as[S_FIXED]);s(" poza kolejnoscia ");u(as[S_OOO]);s(" ponowien ");u(as[S_RETX]);s(" wyslanych ");u(tx_n);s(" bledow ");u(tx_err);s(" pary ");u(pair_n[0]);s("/");u(pair_n[1]);s(" przerwa max ms ");u(gap_max);s(" obrotow ");u(loops);
 if(live&&pl_kind){s(" | odtwarzacz: podanych ");u(live->au_fed);s(" czeka B ");u(live->vw-live->vr);if(pl_kind==2){s(" pokazanych ");u(live->reserved[0]);}s(" dotkniec ");u(live->tw);s(" nacisniec ");u(tap_n);s(" wydluzonych ");u(tap_long);}
 s(" | tryb ");line[ln++]=(char)('A'+stage);s(" opoznienie z telefonu ms srednio ");u(dl_n?dl_sum/dl_n:0);s(" najwiecej ");u(dl_max);dl_n=dl_sum=dl_max=0;
 if(as[S_AUDIO]){nl();at();s("dzwiek: pakietow ");u(as[S_APKT]);s(" zlych ");u(as[S_ABAD]);s(" zgubionych ");u(as[S_ALOST]);s(" zapisow ");u(au[0].writes);s("/");u(au[1].writes);s(" startow ");u(au[0].starts);s("/");u(au[1].starts);s(" odrzuconych ");u(au[0].drops);s("/");u(au[1].drops);s(" bledow ");u(au[0].errs+au[1].errs);s(" kolejka do ");u(au[0].qmax);s("/");u(au[1].qmax);s(" teraz ");u(au_busy(0));s("/");u(au_busy(1));s(" tempo ppm ");if(au[0].ppm<0)s("-");u((DWORD)(au[0].ppm<0?-au[0].ppm:au[0].ppm));s(" wyjscie Hz ");u(au_hz(0));s(" przyciec ");u(au[0].trims);s("/");u(au[1].trims);s(" kanal nawigacji ");u(au_voice_n);s(" mikrofon ");u(mic_n);s(" najglosniej ");u(mic_peak);s(" | muzyka: z telefonu ");u(au_in);s(" na wyjscie ");u(au_pk);s(" suwak ");u(cc->gain?cc->gain-1:100);s(" % wyciszona ");u(cc->muted!=0);au_in=au_pk=0;}
 if(live&&pl_kind){s(" zaleglych klatek ");u(lag());s(" najwiecej ");u(behind_max);s(" prosb o kluczowa ");u(key_n);behind_max=0;
  if(pl_kind==2){s(" pominietych ");u(live->reserved[4]);s(" ms: dekodowanie ");u(live->reserved[1]);s(" w tym procesor ");u(live->reserved[5]);s(" kolory ");u(live->reserved[2]);s(" ekran ");u(live->reserved[3]);}}
 nl();gap_max=0;loops=0;
}
static BOOL again(void){DWORD t;hang_up();hold_set(hok);t=talk();if(t==5)for(t=GetTickCount();iap_live&&!avail&&GetTickCount()-t<3000;)iap_poll(100);hold_set(FALSE);if(auth!=5||!iap_live){hang_up();return FALSE;}return TRUE;}

/* ---- przebieg ---- */
static void dump(void){
 DWORD i,k;if(!state()){text("brak stanu sterownika");return;}
 at();s("stan:");kv("status",st.status);kv("faza",st.phase);kv("hash",st.hash_bad);kv("err",st.last_error);kv("guard",st.guard);kv("oddanie",st.release_state);kv("wlasciciel",st.owner_ops);nl();
 s("  telefon:");kv("pid",st.pid);kv("konfiguracji",st.configs);kv("indeks",st.config_index);kv("wartosc",st.config_value);kv("SET_CONFIG",st.setcfg_rc);kv("dl",st.config_len);kv("mux_if",st.mux_if);nl();
 s("  liczniki:");kv("probe",st.probes);kv("przejecia",st.claims);kv("attach",st.attaches);kv("detach",st.detaches);kv("0x52",st.switches);kv("rc",st.switch_rc);kv("bajtow",st.switch_actual);kv("odp",st.switch_reply);nl();
 for(i=0;i<CPL_CHANNELS;i++){s("  kanal ");u(i);s(":");kv("ep",st.ch[i].ep);kv("open",st.ch[i].open_rc);kv("stan",st.ch[i].state);kv("transferow",st.ch[i].submits);kv("submit",st.ch[i].submit_rc);kv("status",st.ch[i].status);kv("bledow",st.ch[i].errors);nl();}
 for(i=st.events>CPL_LOG?st.events-CPL_LOG:0;i<st.events;i++){k=i%CPL_LOG;s("  zdarzenie ");u(st.ev[k].tick-t0);s(" ms kod ");u(st.ev[k].code);kv("a",st.ev[k].a);kv("b",st.ev[k].b);kv("c",st.ev[k].c);nl();}
}
/* Ustawienia kontrolera USB; tylko odczyt. */
static void result(const WCHAR*name,BOOL ok){WCHAR w[96];w[0]=0;wcat(w,ok?L"  OK      ":L"  NIE     ");wcat(w,name);say(w);}
static DWORD phase=99;
static void prompt(const WCHAR*a,DWORD sec){WCHAR w[2100];if(!win)return;w[0]=0;wcat(w,screen);wcat(w,L"\r\n");wcat(w,a);wnum(w,sec);SetWindowTextW(win,w);UpdateWindow(win);}
/* Czeka, az sterownik przejmie telefon w konfiguracji CarPlay. */
#include "usluga.h"
/* "car": the service, started by the launcher. "proba": the installer asks whether this radio can start the program. */
void DiagEntry(void){
 const WCHAR*cl=GetCommandLineW();
 if(cl&&cl[0]=='p'&&cl[1]=='r'&&cl[2]=='o')ExitProcess(77);
 if(cl&&cl[0]=='c'&&cl[1]=='a'&&cl[2]=='r'){car=TRUE;car_main();}
 ExitProcess(0);
}
