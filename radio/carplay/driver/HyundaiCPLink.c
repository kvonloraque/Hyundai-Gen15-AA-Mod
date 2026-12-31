/* HyundaiCPLink.dll: iPhone jako urzadzenie CarPlay na fabrycznym stosie USB radia (USBware 8.2.6, GEN15).
 *
 * Fabryczny sterownik kompozytowy bierze cale urzadzenie z wynikiem probe 1 i zostaje przy pierwszej konfiguracji,
 * do ktorej pasuje jakis sterownik radia (dla iPhone'a: 2 = audio + HID). My rejestrujemy sie obok niego i dla
 * Apple 05AC:12xx zwracamy wyzszy wynik, wiec dostajemy cale urzadzenie, zanim ktokolwiek otworzy kanaly:
 *   4 konfiguracje  -> konfiguracja 2 jak fabrycznie i zadanie Apple 0x52 (index 4); telefon zglasza sie ponownie,
 *   >= 5            -> konfiguracja z usbmux (ff/fe/02), NCM i Apple Ethernet (ff/fd/01), jak w dzialajacych odbiornikach CarPlay;
 *                      gdy jej nie ma, pierwsza z usbmux i NCM. Otwarcie bulk usbmux.
 * CPL_RELEASE robi to samo co fabryczny kompozyt przy utracie dzieci (c368 w kolejce 2): detach i ponowny dobor,
 * tym razem z naszym probe = 0, wiec telefon wraca do fabrycznej konfiguracji bez restartu.
 *
 * Wszystkie wskazniki stosu zmieniamy tylko pod semaforem A (probe/attach/detach i kolejka 2 maja go zawsze).
 * Nic nie jest zapisywane trwale w radiu; po wyjsciu DLL zostaje w pamieci do restartu.
 * Rejestry kontrolera USB, zegarow i ekranu sa tylko czytane. */
#include <windows.h>
#include "cplink.h"
typedef struct {DWORD rva,size,crc,fnv;} ROM_RANGE;
#include "rom_ranges.h"
HMODULE LoadKernelLibrary(const WCHAR*);
#define UB 0xc0940000UL
#define FN(rva) (UB+(rva))
#define SEM_A 0xc0980bd4UL
#define SEM_B 0xc0980bd0UL
#define Q2_THREAD 0xc0980bc8UL
#define Q2_FLAGS 0xc0980bccUL
#define REG_HEAD 0xc0980be8UL
typedef BOOL (*F_COPY)(void*,const void*,DWORD);typedef DWORD (*F_TID)(HANDLE);
typedef DWORD (*F_REGISTER)(DWORD,const DWORD*,const BYTE*,DWORD,DWORD*);
typedef DWORD (*F_SETCFG)(DWORD,DWORD,DWORD);
typedef DWORD (*F_GETCFG)(DWORD,DWORD,DWORD*);
typedef void  (*F_FREE)(DWORD);
typedef DWORD (*F_EP0)(DWORD,const BYTE*,void*,DWORD,DWORD*,DWORD);
typedef DWORD (*F_SETIF)(DWORD,DWORD);
typedef DWORD (*F_OPEN)(DWORD,DWORD,DWORD,DWORD*);
typedef void  (*F_PIPE)(DWORD);
typedef DWORD (*F_ALLOC)(DWORD);
typedef void  (*F_DONE)(DWORD,DWORD,DWORD);
typedef void  (*F_BULK)(DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,F_DONE);
typedef DWORD (*F_SUBMIT)(DWORD);
typedef DWORD (*F_TASKNEW)(void**,DWORD);
typedef DWORD (*F_TASKADD)(void*,DWORD,void (*)(void*),void*);
typedef void  (*F_TASKFREE)(void*);
typedef void  (*F_NODE)(DWORD);
#define native_register ((F_REGISTER)FN(0xc080))
#define native_setcfg   ((F_SETCFG)FN(0x20b50))
#define native_getcfg   ((F_GETCFG)FN(0x30800))
#define native_free     ((F_FREE)FN(0x5588))
#define native_ep0      ((F_EP0)FN(0xf200))
#define native_setif    ((F_SETIF)FN(0xfb34))
#define native_open     ((F_OPEN)FN(0xef48))
#define native_abort    ((F_PIPE)FN(0xfdf8))
#define native_close    ((F_PIPE)FN(0xe23c))
#define native_alloc    ((F_ALLOC)FN(0xe780))
#define native_bulk     ((F_BULK)FN(0xe92c))
#define native_submit   ((F_SUBMIT)FN(0xf0f8))
#define native_tasknew  ((F_TASKNEW)FN(0x87e8))
#define native_taskadd  ((F_TASKADD)FN(0x8ec4))
#define native_taskfree ((F_TASKFREE)FN(0x9818))
#define native_rematch  ((F_NODE)FN(0xc368))

typedef struct {volatile LONG state;DWORD x,len,seq;DWORD wrapper[3];void*task;BYTE*buf;CPL_TIME queued,done;} XFER;
static F_COPY k_copy;static F_TID k_tid;static HMODULE self;
static volatile LONG control;
static HANDLE wake;                     /* budzi program, gdy skonczy sie transfer */
static CPL_INFO in;                     /* stan pokazywany programowi */
static XFER xf[CPL_CHANNELS];
static __declspec(align(4096)) BYTE rx_mux[CPL_RXMAX],rx_ncm[2][CPL_RXMAX],tx_mux[CPL_TXMAX+4],tx_ncm[2][CPL_TXMAX+4],rx_int[64],ctl_buf[512],ep0_buf[64];
static BYTE ctl_setup[8];static DWORD ctl_len,ncm_want;static void*ctl_task,*ncm_task,*rel_task;
static DWORD semA,semB,q2tid,registration,ifaces[3],ictl[2];     /* usbmux, NCM dane 0, NCM dane 1 */
static DWORD probe(DWORD);static DWORD attach(DWORD);static DWORD detach(DWORD);
static const DWORD ops[9]={(DWORD)&probe,(DWORD)&attach,(DWORD)&detach,0,0,0,0,0,0};
static const BYTE drvname[]="hy_carplay";
#define CAS(p,x,c) InterlockedCompareExchange((LONG*)(p),(x),(c))
#define D(p) (*(const volatile DWORD*)(p))
#define C(p) (*(const volatile BYTE*)(p))

static BOOL kptr(DWORD p,DWORD n){return p>=0xc0000000UL&&p<0xf0000000UL&&n<=0x2000&&p+n<=0xf0000000UL;}
static BOOL rd(DWORD p,void*o,DWORD n){return kptr(p,n)&&k_copy(o,(const void*)p,n);}
static void zero(void*p,DWORD n){BYTE*b=(BYTE*)p;while(n--)*b++=0;}
static void ev(DWORD code,DWORD a,DWORD b,DWORD c){CPL_EVENT*e=&in.ev[in.events%CPL_LOG];e->tick=GetTickCount();e->code=code;e->a=a;e->b=b;e->c=c;in.events++;}
/* ---- zegary: licznik CPU, ramka USB, RTC. Same odczyty; adresy jak w nk.exe (RTC 0x11900058) i USBware (FRINDEX). ---- */
#define PHYS(p) (*(volatile const DWORD*)(0xa0000000UL+(p)))
#define FRINDEX_P 0x1402001cUL
#define RTC_P 0x11900058UL
static DWORD clock_on;                  /* EHCI ma zegar i CAPLENGTH = 0x10, sprawdzone przy uzbrojeniu */
/* Takty CPU wprost z CP0 Count. Nie QueryPerformanceCounter: jego suma skacze, bo jadro dodaje 1 ms co impuls 1024 Hz. */
extern void __asm(char*,...);
static __declspec(noinline) DWORD cpu_count(void){__asm("mfc0 $2,$9");}
static void stamp(CPL_TIME*t){t->q=cpu_count();t->fr=clock_on?PHYS(FRINDEX_P)&0x3fff:0;t->rtc=PHYS(RTC_P);}
static DWORD calibrate(CPL_EDGE*e){
 DWORD n=0,i,q,p,fr,rtc,f,r,rt=0;if(!clock_on)return 0;
 fr=PHYS(FRINDEX_P)&0x3fff;rtc=PHYS(RTC_P);p=cpu_count();
 for(i=0;i<100000&&n+2<=CPL_EDGES&&rt<3;i++){
  f=PHYS(FRINDEX_P)&0x3fff;r=PHYS(RTC_P);q=cpu_count();
  if(f!=fr){e[n].what=0;e[n].q0=p;e[n].q1=q;e[n++].value=fr=f;}
  if(r!=rtc){e[n].what=1;e[n].q0=p;e[n].q1=q;e[n++].value=rtc=r;rt++;}
  p=q;
 }
 return n;
}
/* ---- omijanie okna bledow: faza dudnienia 1024/1000 Hz zalezy tylko od (impuls RTC mod 128), bo 1024/1000 = 128/125 ---- */
static DWORD hold[8],holds;
static void hold_wait(const DWORD*m){
 DWORD i,k,waited=0;if(!(m[0]|m[1]|m[2]|m[3]))return;
 for(i=0;i<30;i++){k=PHYS(RTC_P)&127;if(!((m[k>>5]>>(k&31))&1))break;waited=1;Sleep(1);}
 holds+=waited;
}
static BOOL lockA(void){return semA&&WaitForSingleObject((HANDLE)semA,3000)==WAIT_OBJECT_0;}
static void unlockA(void){ReleaseSemaphore((HANDLE)semA,1,NULL);}

/* ---- dopasowanie: cale urzadzenie Apple ---- */
static BOOL match(DWORD node,DWORD*usb,DWORD*vid,DWORD*pid,DWORD*configs){
 DWORD n[10],iv[12];BYTE d[18];
 if(!rd(node,n,sizeof(n))||n[6]!=1||!n[9]||!rd(n[9],iv,sizeof(iv)))return FALSE;
 if(iv[1]!=0xffffffffUL||iv[2]!=0xffffffffUL||iv[7]||iv[9]||iv[3]!=0x05ac||(iv[4]>>8)!=0x12||!iv[6]||(iv[6]&3))return FALSE;
 if(!rd(iv[6]+0x40,d,18)||d[0]!=18||d[1]!=1||(DWORD)(d[8]|(d[9]<<8))!=iv[3]||(DWORD)(d[10]|(d[11]<<8))!=iv[4]||!d[17])return FALSE;
 *usb=iv[6];*vid=iv[3];*pid=iv[4];*configs=d[17];return TRUE;
}
static DWORD switch_t;
static DWORD probe(DWORD node){
 DWORD u,v,p,c;in.probes++;
 if(in.switches&&GetTickCount()-switch_t>15000)in.switches=0;      /* dawna nieudana proba nie blokuje telefonu do restartu radia */
 if(!in.enabled||in.phase==PH_READY||in.phase==PH_SWITCHED||in.phase==PH_FAILED||!match(node,&u,&v,&p,&c))return 0;
 if(c<5&&in.switches>=2)return 0;       /* telefon nie chce sie przelaczyc: oddaj go radiu */
 in.claims++;return 100;
}

/* ---- konfiguracja ---- */
/* 0 = nie dla nas, 1 = usbmux i co najmniej jedna para NCM, 2 = takze Apple Ethernet: ta dziala z CarPlay. */
static DWORD wanted(DWORD cfg,DWORD len){
 DWORD i,mux=0,ctl=0,dat=0,eth=0;
 for(i=0;i+2<=len&&C(cfg+i);i+=C(cfg+i))if(C(cfg+i+1)==4&&i+9<=len){
  if(C(cfg+i+5)==0xff&&C(cfg+i+6)==0xfe&&C(cfg+i+7)==2)mux++;
  if(C(cfg+i+5)==0xff&&C(cfg+i+6)==0xfd&&C(cfg+i+7)==1)eth=1;
  if(C(cfg+i+5)==2&&C(cfg+i+6)==0x0d)ctl++;
  if(C(cfg+i+5)==0x0a&&C(cfg+i+3)==1&&C(cfg+i+4)==2)dat++;
 }
 return mux==1&&ctl&&dat?1+eth:0;
}
static DWORD find_config(DWORD usb,DWORD count){
 DWORD i,t,p,rc,ok,best=0,at=0xffffffffUL;
 for(i=0;i<count&&i<16;i++)for(t=0;t<3;t++){
  p=0;rc=native_getcfg(usb,i,&p);if(rc||!p)continue;
  ok=C(p+1)==2?wanted(p,C(p+2)|((DWORD)C(p+3)<<8)):0;native_free(p);
  if(ok>best){best=ok;at=i;}
  break;
 }
 return at;
}
/* Adres karty sieciowej radia: telefon podaje go jako 12 cyfr szesnastkowych w napisie iMACAddress. Bez niego program uzywa wlasnego. */
static void mac_read(DWORD usb,DWORD index){
 BYTE q[8]={0x80,6,0,3,9,4,26,0},m[6];DWORD n=0,i,c;q[2]=(BYTE)index;
 for(i=0;i<sizeof(ep0_buf);i++)ep0_buf[i]=0;
 if(native_ep0(usb,q,ep0_buf,0,&n,2000)||n!=26||ep0_buf[0]!=26||ep0_buf[1]!=3)return;
 for(i=0;i<12;i++){c=ep0_buf[2+2*i];if(ep0_buf[3+2*i])return;
  if(c>='0'&&c<='9')c-='0';else if((c|32)>='a'&&(c|32)<='f')c=(c|32)-'a'+10;else return;
  m[i/2]=(BYTE)(i&1?m[i/2]|c:c<<4);}
 if((m[0]&1)||!(m[0]|m[1]|m[2]|m[3]|m[4]|m[5]))return;
 for(i=0;i<6;i++)in.mac[i]=m[i];
 in.mac_ok=1;
}
/* Tablica interfejsow USBware: usb+0x3c, 40 B na wpis, +8 deskryptor. Pary NCM w kolejnosci deskryptorow. */
static BOOL map_interfaces(DWORD usb){
 DWORD tab=D(usb+0x3c),cfg=D(usb+0x54),n,i,d,pair=0,len,k,cur=0xff,alt=0,str=0;
 if(!tab||!cfg)return FALSE;
 n=C(cfg+4);len=C(cfg+2)|((DWORD)C(cfg+3)<<8);in.config_len=len;in.config_value=C(cfg+5);
 ifaces[0]=ifaces[1]=ifaces[2]=ictl[0]=ictl[1]=0;in.mux_if=0xffffffffUL;in.ncm_int[0]=in.ncm_int[1]=in.mac_ok=0;
 for(i=0;i<n;i++){
  d=D(tab+40*i+8);if(!d)return FALSE;
  if(C(d+5)==0xff&&C(d+6)==0xfe&&C(d+7)==2){ifaces[0]=tab+40*i;in.mux_if=C(d+2);}
  else if(C(d+5)==2&&C(d+6)==0x0d&&pair<2){in.ncm_ctl[pair]=C(d+2);ictl[pair]=tab+40*i;}
  else if(C(d+5)==0x0a&&pair<2){ifaces[1+pair]=tab+40*i;in.ncm_data[pair]=C(d+2);pair++;}
 }
 for(k=0;k+2<=len&&C(cfg+k);k+=C(cfg+k)){                /* punkty koncowe wariantu alt 1 interfejsow danych */
  if(C(cfg+k+1)==4){cur=C(cfg+k+2);alt=C(cfg+k+3);}
  else if(C(cfg+k+1)==0x24&&C(cfg+k+2)==0x0f&&C(cfg+k)>=13&&pair&&cur==in.ncm_ctl[0])str=C(cfg+k+3);
  else if(C(cfg+k+1)==5&&(C(cfg+k+3)&3)==3){for(i=0;i<pair;i++)if(cur==in.ncm_ctl[i]&&(C(cfg+k+2)&0x80))in.ncm_int[i]=C(cfg+k+2);}
  else if(C(cfg+k+1)==5&&(C(cfg+k+3)&3)==2){
   DWORD e=C(cfg+k+2);
   if(cur==in.mux_if)in.ch[e&0x80?CH_MUX_IN:CH_MUX_OUT].ep=e;
   for(i=0;i<pair;i++)if(cur==in.ncm_data[i]&&alt==1){if(e&0x80)in.ncm_in[i]=e;else in.ncm_out[i]=e;}
  }
 }
 if(str)mac_read(usb,str);
 return ifaces[0]&&in.ch[CH_MUX_IN].ep&&in.ch[CH_MUX_OUT].ep;
}
static BOOL open_channel(DWORD c,DWORD iface){
 DWORD p=0,rc=native_open(iface,in.ch[c].ep,1,&p);
 in.ch[c].open_rc=rc;in.ch[c].pipe=rc?0:p;ev(5,c,in.ch[c].ep,rc);
 if(rc||!p)return FALSE;
 xf[c].x=0;CAS(&xf[c].state,CH_READY,CAS(&xf[c].state,0,0));return TRUE;
}
static DWORD attach(DWORD node){
 static const BYTE apple[8]={0xc0,0x52,0,0,4,0,1,0};
 DWORD u,v,p,c,i;
 in.attaches++;
 if(!in.enabled||!match(node,&u,&v,&p,&c))return 8;
 in.node=node;in.usb=u;in.vid=v;in.pid=p;in.configs=c;ev(2,p,c,node);
 if(c<5){
  in.switches++;switch_t=GetTickCount();in.phase=PH_SWITCHED;in.config_index=1;
  in.setcfg_rc=native_setcfg(u,1,1);ev(3,1,in.setcfg_rc,0);    /* konfiguracja 2, jak w probie test version */
  for(i=0;i<sizeof(ep0_buf);i++)ep0_buf[i]=0;
  in.switch_actual=0;in.switch_rc=native_ep0(u,apple,ep0_buf,0,&in.switch_actual,5000);in.switch_reply=ep0_buf[0];
  ev(4,in.switch_rc,in.switch_actual,in.switch_reply);
  return 0;
 }
 /* PH_FAILED dopiero po rzeczywistym bledzie: program czyta stan takze w trakcie przejecia (raport test version 003). */
 i=find_config(u,c);in.config_index=i;
 if(i==0xffffffffUL){ev(3,i,0xffffffffUL,0);in.phase=PH_FAILED;return 0;}
 in.setcfg_rc=native_setcfg(u,i,1);ev(3,i,in.setcfg_rc,C(u+9));
 if(in.setcfg_rc||!map_interfaces(u)){in.phase=PH_FAILED;return 0;}
 in.phase=open_channel(CH_MUX_IN,ifaces[0])&&open_channel(CH_MUX_OUT,ifaces[0])?PH_READY:PH_FAILED;
 return 0;                              /* takze przy bledzie zostajemy wlascicielem; CPL_RELEASE oddaje telefon */
}
static DWORD detach(DWORD node){
 DWORD c;
 if(node!=in.node){ev(6,0xffffffffUL,node,in.node);return 0;}
 in.detaches++;ev(6,in.phase,node,0);
 if(in.phase!=PH_SWITCHED)in.switches=0;  /* telefon odlaczony: nastepny (albo ten sam) zaczyna od nowa */
 for(c=0;c<CPL_CHANNELS;c++)if(in.ch[c].pipe)native_abort(in.ch[c].pipe);
 for(c=0;c<CPL_CHANNELS;c++){
  if(in.ch[c].pipe)native_close(in.ch[c].pipe);
  in.ch[c].pipe=in.ch[c].ep=0;CAS(&xf[c].state,CH_CLOSED,CAS(&xf[c].state,0,0));xf[c].x=0;   /* X nalezy do starego urzadzenia */
 }
 in.phase=in.enabled?PH_GONE:PH_RELEASED;in.node=in.usb=0;in.ncm_open[0]=in.ncm_open[1]=0;ifaces[0]=ifaces[1]=ifaces[2]=ictl[0]=ictl[1]=0;
 return 0;
}

/* ---- transfery ---- */
static void done(DWORD x,DWORD ctx,DWORD status){
 DWORD c;
 for(c=0;c<CPL_CHANNELS;c++)if(ctx==(DWORD)&xf[c])break;
 if(c==CPL_CHANNELS||xf[c].x!=x||CAS(&xf[c].state,0,0)!=CH_BUSY)return;   /* spozniony po odlaczeniu */
 stamp(&xf[c].done);in.ch[c].status=status;in.ch[c].actual=D(x+0x14);
 if(status||in.ch[c].actual>xf[c].len){in.ch[c].errors++;ev(10,c,status,in.ch[c].actual);CAS(&xf[c].state,CH_ERROR,CH_BUSY);}
 else CAS(&xf[c].state,(c&1)?CH_READY:CH_DONE,CH_BUSY);
 if(wake)SetEvent(wake);                /* watek USBware, ktory w tym samym miejscu sam zwalnia semafory */
}
/* Kolejka 2: wlasciwy watek i oba semafory zajete, inaczej nic nie ruszamy. */
static BOOL guard(void){
 DWORD a,b,t=k_tid(GetCurrentThread());
 a=WaitForSingleObject((HANDLE)semA,0);if(a==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)semA,1,NULL);
 b=WaitForSingleObject((HANDLE)semB,0);if(b==WAIT_OBJECT_0)ReleaseSemaphore((HANDLE)semB,1,NULL);
 in.guard=(t==q2tid?0:1)|(a==WAIT_TIMEOUT?0:2)|(b==WAIT_TIMEOUT?0:4);return !in.guard;
}
static void bulk_task(void*ctx){
 XFER*t=(XFER*)ctx;DWORD c=(DWORD)(t-xf),rc;void*k;
 if(c>=CPL_CHANNELS)return;
 k=t->task;t->task=0;
 if(CAS(&t->state,0,0)==CH_QUEUED){
  if(!guard()||!in.ch[c].pipe||in.phase!=PH_READY)CAS(&t->state,CH_ERROR,CH_QUEUED);
  else{
   if(!t->x)t->x=native_alloc(in.usb);
   if(!t->x)CAS(&t->state,CH_ERROR,CH_QUEUED);
   else{
    if(!(c&1))t->len=c==CH_NCM_INT?16:CPL_RXMAX;
    t->wrapper[0]=(DWORD)t->buf;t->wrapper[1]=t->wrapper[2]=0;
    t->seq++;in.ch[c].submits++;
    stamp(&t->queued);CAS(&t->state,CH_BUSY,CH_QUEUED);
    native_bulk(t->x,in.ch[c].pipe,(DWORD)t,(DWORD)t->wrapper,t->len,(c&1)?0:4,0,done);
    rc=native_submit(t->x);in.ch[c].submit_rc=rc;
    if(rc&&rc!=2){in.ch[c].errors++;ev(10,c,0x10000|rc,0);CAS(&t->state,CH_ERROR,CH_BUSY);}
   }
  }
 }
 if(k)native_taskfree(k);
}
static void ctl_run(void*ctx){
 void*k=ctl_task;(void)ctx;ctl_task=0;
 if(guard()&&in.phase==PH_READY){
  in.ctl_actual=0;in.ctl_rc=native_ep0(in.usb,ctl_setup,ctl_len?ctl_buf:0,0,&in.ctl_actual,2000);
  ev(7,*(DWORD*)ctl_setup,in.ctl_rc,in.ctl_actual);in.ctl_state=CH_DONE;
 }else in.ctl_state=CH_ERROR;
 if(k)native_taskfree(k);
}
static void ncm_run(void*ctx){
 void*k=ncm_task;DWORD p=ncm_want;(void)ctx;ncm_task=0;in.ncm_rc=0xffffffffUL;
 if(guard()&&in.phase==PH_READY&&p<2&&ifaces[1+p]){
  DWORD c=CH_NCM_IN+2*p;
  in.ncm_rc=native_setif(ifaces[1+p],1);ev(8,p,in.ncm_data[p],in.ncm_rc);
  if(!in.ncm_rc){
   in.ch[c].ep=in.ncm_in[p];in.ch[c+1].ep=in.ncm_out[p];
   in.ncm_open[p]=open_channel(c,ifaces[1+p])&&open_channel(c+1,ifaces[1+p])?1:0xfe;
   if(!p&&in.ncm_open[0]==1&&in.ncm_int[0]&&ictl[0]){in.ch[CH_NCM_INT].ep=in.ncm_int[0];open_channel(CH_NCM_INT,ictl[0]);}   /* brak powiadomien nie przeszkadza */
  }else in.ncm_open[p]=0xff;
 }else if(p<2)in.ncm_open[p]=0xff;
 if(k)native_taskfree(k);
}
static void rel_run(void*ctx){
 void*k=rel_task;DWORD n=in.node,row[3];(void)ctx;rel_task=0;
 if(guard()&&n&&!in.enabled){
  native_rematch(n);                     /* nasz detach, potem fabryczny dobor sterownika */
  if(rd(n,row,4)&&row[0]&&rd(row[0],row,12)){in.owner_ops=row[0];in.owner_name=row[2];}
  in.release_state=CH_DONE;ev(9,in.owner_ops,0,0);
 }else in.release_state=n?CH_ERROR:CH_DONE;
 if(k)native_taskfree(k);
}
static DWORD queue(void**slot,void (*fn)(void*),void*ctx){      /* pod A */
 void*k=0;
 if(*slot)return IO_PENDING;
 if(native_tasknew(&k,2)||!k)return IO_QUEUE;
 *slot=k;
 if(native_taskadd(k,0,fn,ctx)){*slot=0;native_taskfree(k);return IO_QUEUE;}
 return IO_OK;
}

/* ---- uzbrojenie ---- */
static const DWORD crc4[16]={0,0x1db71064UL,0x3b6e20c8UL,0x26d930acUL,0x76dc4190UL,0x6b6b51f4UL,0x4db26158UL,0x5005713cUL,
  0xedb88320UL,0xf00f9344UL,0xd6d6a3e8UL,0xcb61b38cUL,0x9b64c2b0UL,0x86d3d2d4UL,0xa00ae278UL,0xbdbdf21cUL};
static BOOL sums(DWORD p,DWORD size,DWORD*crc,DWORD*fnv){
 BYTE b[64];DWORD j,k,n,c=0xffffffffUL,f=0x811c9dc5UL;
 for(j=0;j<size;j+=n){
  n=size-j;if(n>64)n=64;if(!rd(p+j,b,n))return FALSE;
  for(k=0;k<n;k++){c^=b[k];c=(c>>4)^crc4[c&15];c=(c>>4)^crc4[c&15];f=(f^b[k])*0x01000193UL;}
 }
 *crc=c^0xffffffffUL;*fnv=f;return TRUE;
}
static BOOL verify(void){
 HMODULE m=GetModuleHandleW(L"USBware.dll");DWORD i,c,f;
 if(!m||(DWORD)GetProcAddressW(m,L"UWD_IOControl")!=FN(0x2dd8)){in.status=101;return FALSE;}
 for(i=0;i<sizeof(rom_ranges)/sizeof(rom_ranges[0]);i++){
  in.hash_bad=rom_ranges[i].rva;if(!sums(UB+rom_ranges[i].rva,rom_ranges[i].size,&c,&f)){in.status=102;return FALSE;}
  if(c!=rom_ranges[i].crc||f!=rom_ranges[i].fnv){in.status=103;return FALSE;}
 }
 in.hash_bad=0;return TRUE;
}
/* Wszystkie osiem fabrycznych sterownikow (obok moze juz byc sterownik Android Auto, on pomija Apple) i zadnego urzadzenia bez sterownika. */
static BOOL factory_state(void){
 static const DWORD want[8]={0x407f8,0x407d4,0x407ac,0x40788,0x40764,0x40380,0x40350,0x4032c};
 DWORD h[3],r[8],p,i,n,have=0;
 if(!rd(REG_HEAD,h,12)){in.status=104;return FALSE;}
 if(h[2]){in.status=105;return FALSE;}            /* cos juz podlaczone bez sterownika (np. telefon) */
 p=h[0];
 for(n=0;p;n++){if(n==16||!rd(p,r,32)){in.status=106;return FALSE;}for(i=0;i<8;i++)if(r[0]==FN(want[i]))have|=1UL<<i;p=r[4];}
 if(have!=255){in.status=106;return FALSE;}
 return TRUE;
}
static void arm(const WCHAR*path){
 HMODULE pin;DWORD q,f;
 if(registration){                      /* druga proba bez restartu radia; telefon trzeba podlaczyc od nowa */
  if(!lockA()){in.status=111;return;}
  if(!in.enabled&&!in.node){in.switches=0;in.release_state=0;in.owner_ops=0;in.phase=PH_IDLE;in.enabled=1;ev(1,registration,1,0);}
  in.status=in.enabled?10:107;unlockA();return;
 }
 if(!verify())return;
 if(!rd(SEM_A,&semA,4)||!rd(SEM_B,&semB,4)||!rd(Q2_THREAD,&q,4)||!rd(Q2_FLAGS,&f,4)||!semA||!semB||semA==semB||!q||((f&255)&0xe)!=6){semA=0;in.status=108;return;}
 q2tid=k_tid((HANDLE)q);if(!q2tid){in.status=109;return;}
 pin=LoadKernelLibrary(path);if(!pin||pin!=self){in.last_error=GetLastError();in.status=110;return;}    /* przypiecie: wywolania zwrotne */
 if(!lockA()){in.status=111;return;}
 if(factory_state()){
  in.enabled=1;q=native_register(1,ops,drvname,0,&registration);
  clock_on=(PHYS(0x1402101cUL)&0x20000UL)&&(PHYS(0x14021000UL)&2)&&(PHYS(0x14020000UL)&0xff)==0x10;
  if(q||!registration){in.enabled=0;in.last_error=q;in.status=112;}else{in.registered=registration;in.status=10;ev(1,registration,0,0);}
 }
 unlockA();
}

/* ---- uklad MFi CP2.0B (I2C 0x11) przez fabryczny I2CBus.dll ----
 * Ta sama droga i te same kontrole co MFiProbe04, ktory w tym radiu odczytal certyfikat i zrobil poprawny podpis.
 * Jedyne zapisy: dlugosc wyzwania, wyzwanie i start podpisu. Zadnego resetu ukladu. */
typedef int (*F_IIC)(DWORD slave,DWORD reg,BYTE*b,DWORD n);
#define I2C_READ 0xc08a2a3cUL
#define I2C_WRITE 0xc08a2a10UL
static BYTE mfi_buf[1920],mfi_cert[1920];static DWORD mfi_len,mfi_polls;
static BOOL mfi_r(DWORD reg,BYTE*b,DWORD n){DWORD i;for(i=0;i<3;i++){if(((F_IIC)I2C_READ)(0x11,reg,b,n)==1)return TRUE;Sleep(20);}return FALSE;}
static BOOL mfi_w(DWORD reg,BYTE*b,DWORD n){return ((F_IIC)I2C_WRITE)(0x11,reg,b,n)==1;}
static DWORD mfi_open(void){
 static const BYTE id[8]={3,1,2,0,0,0,2,0};static BYTE x[8];HMODULE m;DWORD i,k,n,c,f;
 if(mfi_len)return 0;
 m=GetModuleHandleW(L"I2CBus.dll");if(!m)return MFI_MODULE;
 if((DWORD)GetProcAddressW(m,L"IICReadDataD")!=I2C_READ||(DWORD)GetProcAddressW(m,L"IICWriteDataD")!=I2C_WRITE)return MFI_ADDR;
 if(!sums(0xc08a1824UL,5352,&c,&f)||c!=0x3ccf214aUL||f!=0xad657357UL)return MFI_HASH;
 for(k=0;k<2;k++){if(!mfi_r(0,x,8))return MFI_IDREAD;for(i=0;i<8;i++)if(x[i]!=id[i])return MFI_ID;Sleep(20);}
 if(!mfi_r(0x30,x,2))return MFI_LEN;
 n=((DWORD)x[0]<<8)|x[1];if(n<256||n>sizeof(mfi_cert))return MFI_LEN;
 for(i=0;i<n;i+=128)if(!mfi_r(0x31+i/128,mfi_buf+i,n-i<128?n-i:128))return MFI_CERT;
 if(mfi_buf[0]!=0x30||mfi_buf[1]!=0x82||(((DWORD)mfi_buf[2]<<8)|mfi_buf[3])+4!=n)return MFI_DER;
 for(i=0;i<n;i++)mfi_cert[i]=mfi_buf[i];
 mfi_len=n;return 0;
}
static DWORD mfi_sign(const BYTE*challenge){
 static BYTE x[20];DWORD i,rc=mfi_open();mfi_polls=0;if(rc)return rc;
 if(!mfi_r(0x10,x,1)||(x[0]&&(x[0]&0xf0)!=0x10))return MFI_BUSY;
 x[0]=0;x[1]=20;if(!mfi_w(0x20,x,2))return MFI_WLEN;
 for(i=0;i<20;i++)x[i]=challenge[i];
 if(!mfi_w(0x21,x,20))return MFI_WDATA;
 x[0]=1;if(!mfi_w(0x10,x,1))return MFI_START;
 for(;;){
  if(++mfi_polls>25)return MFI_TIMEOUT;
  Sleep(200);if(((F_IIC)I2C_READ)(0x11,0x10,x,1)!=1)continue;   /* zajety uklad nie odpowiada */
  if(x[0]&0x80)return MFI_CHIP;
  if((x[0]&0x70)==0x10)break;
 }
 if(!mfi_r(0x11,x,2)||x[0]||x[1]!=128)return MFI_SIGLEN;
 return mfi_r(0x12,mfi_buf,128)?0:MFI_SIGREAD;
}

/* ---- odczyt ustawien kontrolera (Au1300) ----
 * Te same adresy KSEG1 czyta i zapisuje fabryczny USBware (98d8). My tylko czytamy, wylacznie z tej listy. */
#define USBBLK 0x14020000UL
#define REG(off) (*(volatile const DWORD*)(0xa0000000UL+USBBLK+(off)))
/* Harmonogram okresowy: 1024 wskazniki, w kazdej ramce lancuch elementow. Sam odczyt pamieci RAM pod adresami, ktorych uzywa kontroler.
 * Dla kazdego elementu 4 pierwsze slowa: lacze, punkt koncowy i maska mikroramek (S-mask) mowia, co i kiedy radio robi w kazdej ramce. */
static BOOL ram(DWORD p){return p>=0x1000&&p<0x0ffff000UL&&!(p&3);}
static DWORD periodic_read(DWORD*o){
 static DWORD node[12],cnt[12];DWORD list,f,p,k,i,j,n=0,m=0;
 if(!clock_on||!(PHYS(0x14020010UL)&0x10))return 0;
 list=PHYS(0x14020024UL)&0xfffff000UL;if(!ram(list))return 0;
 for(f=0;f<1024;f++){
  p=PHYS(list+4*f);
  for(k=0;k<16&&!(p&1);k++){
   i=p&0xffffffe0UL;if(!ram(i))break;
   for(j=0;j<m&&node[j]!=(i|(p&6));j++);
   if(j==m){if(m==12)break;node[m]=i|(p&6);cnt[m++]=0;}
   cnt[j]++;p=PHYS(i);
  }
 }
 for(j=0;j<m;j++){i=node[j]&~31UL;o[n++]=node[j]|1;o[n++]=cnt[j];for(k=0;k<4;k++){o[n++]=i+4*k;o[n++]=PHYS(i+4*k);}}
 return n;
}
static DWORD regs_read(DWORD group,DWORD*o){
 static const WORD ctl[]={0x1000,0x1004,0x1010,0x1014,0x1018,0x101c,0x1020,0x1028,0x102c,0x1030,0x1034,0x10c0,0x10c4,0x10c8};
 static const WORD op[]={0x00,0x04,0x08,0x0c,0x14,0x18,0x40,0x44};
 static const DWORD clk[]={0x11900014,0x11900020,0x11900024,0x11900028,0x1190003c,0x11900040,0x11900044,0x11900058,0x11900060,0x11900064,
  0x15000004,0x1500000c,0x15000010,0x15000014,0x15000018,0x1500001c};
 DWORD i,n=0,cap;
 if(group==REGS_PERIODIC)return periodic_read(o);
 if(group==REGS_CLOCKS){for(i=0;i<sizeof(clk)/sizeof(clk[0]);i++){o[n++]=clk[i];o[n++]=PHYS(clk[i]);}return n;}
 if(group==REGS_MAIN)for(i=0;i<sizeof(ctl)/sizeof(ctl[0]);i++){o[n++]=USBBLK+ctl[i];o[n++]=REG(ctl[i]);}
 if(!(REG(0x101c)&0x20000UL)||!(REG(0x1000)&2))return n;      /* EHCI bez zegara: nie dotykaj */
 cap=REG(0);
 if(group==REGS_MAIN){
  o[n++]=USBBLK;o[n++]=cap;for(i=4;i<12;i+=4){o[n++]=USBBLK+i;o[n++]=REG(i);}
  cap&=0xff;if(cap<0x0c||cap>0x40||(cap&3))return n;
  for(i=0;i<sizeof(op)/sizeof(op[0]);i++){o[n++]=USBBLK+cap+op[i];o[n++]=REG(cap+op[i]);}
 }else if((cap&0xff)==0x10)for(i=0x90;i<0xa0;i+=4){o[n++]=USBBLK+i;o[n++]=REG(i);}
 return n;
}

/* ---- interfejs strumieniowy ---- */
BOOL WINAPI DllMain(HMODULE h,DWORD reason,void*r){(void)r;if(reason==1)self=h;return TRUE;}
DWORD WINAPI CPL_Init(DWORD a,DWORD b){
 HMODULE core=GetModuleHandleW(L"coredll.dll");(void)a;(void)b;
 if(!core)return 0;
 k_copy=(F_COPY)GetProcAddressW(core,L"CeSafeCopyMemory");k_tid=(F_TID)GetProcAddressW(core,L"GetThreadId");
 if(!k_copy||!k_tid)return 0;
 if(!wake)wake=CreateEventW(NULL,FALSE,FALSE,CPL_WAKE);
 if(!in.magic){in.magic=CPL_MAGIC;in.size=sizeof(in);xf[0].buf=rx_mux;xf[1].buf=tx_mux;xf[2].buf=rx_ncm[0];xf[3].buf=tx_ncm[0];xf[4].buf=rx_ncm[1];xf[5].buf=tx_ncm[1];xf[6].buf=rx_int;}
 return CPL_MAGIC;
}
BOOL WINAPI CPL_Deinit(DWORD c){(void)c;return registration==0;}
DWORD WINAPI CPL_Open(DWORD c,DWORD a,DWORD s){(void)a;(void)s;return c==CPL_MAGIC?CPL_MAGIC:0;}
BOOL WINAPI CPL_Close(DWORD c){(void)c;return TRUE;}
DWORD WINAPI CPL_Read(DWORD c,void*b,DWORD n){(void)c;(void)b;(void)n;return (DWORD)-1;}
DWORD WINAPI CPL_Write(DWORD c,const void*b,DWORD n){(void)c;(void)b;(void)n;return (DWORD)-1;}
DWORD WINAPI CPL_Seek(DWORD c,LONG d,DWORD o){(void)c;(void)d;(void)o;return (DWORD)-1;}
void WINAPI CPL_PowerUp(DWORD c){(void)c;}
void WINAPI CPL_PowerDown(DWORD c){(void)c;}
static void info_sync(void){DWORD c;for(c=0;c<CPL_CHANNELS;c++)in.ch[c].state=(DWORD)xf[c].state;}
/* Tylko zadania klasy CDC/NCM do interfejsow sterujacych NCM. */
static BOOL ctl_allowed(const BYTE*s,DWORD len){
 DWORD n=s[6]|((DWORD)s[7]<<8);
 if((s[0]!=0x21&&s[0]!=0xa1)||s[1]<0x40||s[1]>0x8a||s[5]||(s[4]!=in.ncm_ctl[0]&&s[4]!=in.ncm_ctl[1])||n>sizeof(ctl_buf))return FALSE;
 return s[0]==0x21?len==n:len==0;
}
BOOL WINAPI CPL_IOControl(DWORD ctx,DWORD code,void*input,DWORD nin,void*output,DWORD nout,DWORD*ret){
 static WCHAR path[MAX_PATH];static BYTE stage[CPL_TXMAX+4];
 CPL_IO io;DWORD n=0,c=0,i,st,len=0;BOOL ok=FALSE;const BYTE*src=0;
 if(ctx!=CPL_MAGIC||!output||!ret||!k_copy(ret,&n,4)){SetLastError(87);return FALSE;}
 if(CAS(&control,1,0)){SetLastError(170);return FALSE;}
 zero(&io,sizeof(io));io.magic=CPL_MAGIC;
 if(code==CPL_ARM||code==CPL_STATE){
  if(nout<sizeof(in))goto bad;
  if(code==CPL_ARM){if(!input||nin<4||nin>sizeof(path)||(nin&1)||!k_copy(path,input,nin)||path[nin/2-1])goto bad;arm(path);}
  if(semA&&!lockA())goto bad;
  info_sync();ok=k_copy(output,&in,sizeof(in));if(semA)unlockA();
  n=ok?sizeof(in):0;goto out;
 }
 if(nout<sizeof(io)||nin>sizeof(stage)||(nin&&(!input||!k_copy(stage,input,nin))))goto bad;
 if(!registration){io.result=IO_NOT_READY;goto reply;}
 if(code==CPL_REGS){                    /* bez semafora: niczego w stosie nie zmienia */
  static DWORD r[128];
  if(nin!=4||*(DWORD*)stage>REGS_PERIODIC||nout<sizeof(io)+sizeof(r)){io.result=IO_REFUSED;goto reply;}
  len=4*regs_read(*(DWORD*)stage,r);if(!k_copy((BYTE*)output+sizeof(io),r,len))len=0;
  goto reply;
 }
 if(code==CPL_CAL){
  static CPL_EDGE e[CPL_EDGES];
  if(nout<sizeof(io)+sizeof(e)){io.result=IO_REFUSED;goto reply;}
  len=calibrate(e)*sizeof(CPL_EDGE);if(!k_copy((BYTE*)output+sizeof(io),e,len))len=0;
  goto reply;
 }
 if(code==CPL_HOLD){
  if(nin!=32){io.result=IO_REFUSED;goto reply;}
  io.actual=holds;for(i=0;i<8;i++)hold[i]=((DWORD*)stage)[i];
  goto reply;
 }
 if(code==CPL_MFI){                     /* bez semafora A: podpis trwa do kilku sekund, a stosu USB nie rusza */
  if(nin<4||*(DWORD*)stage>1||nin!=(*(DWORD*)stage?24UL:4UL)||nout<sizeof(io)+sizeof(mfi_buf)){io.result=IO_REFUSED;goto reply;}
  io.status=*(DWORD*)stage?mfi_sign(stage+4):mfi_open();io.actual=mfi_polls;
  if(!io.status){len=*(DWORD*)stage?128:mfi_len;if(!k_copy((BYTE*)output+sizeof(io),*(DWORD*)stage?mfi_buf:mfi_cert,len)){len=0;io.result=IO_REFUSED;}}
  goto reply;
 }
 if(code==CPL_SEND||code==CPL_RECV)hold_wait(code==CPL_SEND?hold+4:hold);
 if(!lockA()){io.result=IO_LOCK;goto reply;}
 switch(code){
 case CPL_SEND:case CPL_RECV:
  c=nin>=4?*(DWORD*)stage:99;
  if(c>=CPL_CHANNELS||(c&1)!=(DWORD)(code==CPL_SEND)||(code==CPL_SEND?nin<5:(nin!=4||nout<sizeof(io)+CPL_RXMAX))){io.result=IO_REFUSED;break;}
  st=(DWORD)CAS(&xf[c].state,0,0);io.state=st;io.status=in.ch[c].status;io.actual=in.ch[c].actual;io.seq=xf[c].seq;io.queued=xf[c].queued;io.done=xf[c].done;
  if(in.phase!=PH_READY||!in.ch[c].pipe){io.result=IO_NOT_READY;break;}
  if(st==CH_ERROR){io.result=IO_REFUSED;break;}
  if(code==CPL_SEND){
   if(st!=CH_READY){io.result=IO_PENDING;break;}
   len=nin-4;for(i=0;i<len;i++)xf[c].buf[i]=stage[4+i];
   xf[c].len=len;len=0;CAS(&xf[c].state,CH_QUEUED,CH_READY);io.result=queue(&xf[c].task,bulk_task,&xf[c]);
   if(io.result)CAS(&xf[c].state,CH_READY,CH_QUEUED);
  }else{
   if(st==CH_DONE){
    len=in.ch[c].actual;if(!k_copy((BYTE*)output+sizeof(io),xf[c].buf,len))
    {len=0;io.result=IO_REFUSED;break;}
    CAS(&xf[c].state,CH_READY,CH_DONE);
   }else if(st!=CH_READY){io.result=IO_PENDING;break;}
   else io.result=IO_PENDING;
   CAS(&xf[c].state,CH_QUEUED,CH_READY);
   if(queue(&xf[c].task,bulk_task,&xf[c]))CAS(&xf[c].state,CH_READY,CH_QUEUED);
  }
  break;
 case CPL_CONTROL:
  if(nin<8||in.phase!=PH_READY||!ctl_allowed(stage,nin-8)||in.ctl_state==CH_QUEUED){io.result=IO_REFUSED;break;}
  for(i=0;i<8;i++)ctl_setup[i]=stage[i];for(i=0;i<sizeof(ctl_buf);i++)ctl_buf[i]=i<nin-8?stage[8+i]:0;
  ctl_len=stage[6]|((DWORD)stage[7]<<8);in.ctl_state=CH_QUEUED;io.result=queue(&ctl_task,ctl_run,0);
  if(io.result)in.ctl_state=CH_ERROR;
  break;
 case CPL_CTLREAD:
  io.state=in.ctl_state;io.status=in.ctl_rc;io.actual=in.ctl_actual;
  if(in.ctl_state!=CH_DONE){io.result=in.ctl_state==CH_QUEUED?IO_PENDING:IO_REFUSED;break;}
  len=in.ctl_actual>sizeof(ctl_buf)?0:in.ctl_actual;if(len>nout-sizeof(io))len=nout-sizeof(io);src=ctl_buf;
  if(!k_copy((BYTE*)output+sizeof(io),src,len))len=0;
  break;
 case CPL_NCMOPEN:
  if(nin!=4||*(DWORD*)stage>1||in.phase!=PH_READY||in.ncm_open[*(DWORD*)stage]){io.result=IO_REFUSED;break;}
  if(ncm_task){io.result=IO_PENDING;break;}
  ncm_want=*(DWORD*)stage;io.result=queue(&ncm_task,ncm_run,0);
  break;
 case CPL_RELEASE:
  in.enabled=0;                          /* od teraz probe = 0, takze po ponownym podlaczeniu */
  if(!in.node){in.phase=PH_RELEASED;in.release_state=CH_DONE;break;}
  if(in.release_state==CH_QUEUED){io.result=IO_PENDING;break;}
  in.release_state=CH_QUEUED;io.result=queue(&rel_task,rel_run,0);if(io.result)in.release_state=CH_ERROR;
  break;
 default:io.result=IO_REFUSED;
 }
 unlockA();
 reply:ok=k_copy(output,&io,sizeof(io));n=ok?sizeof(io)+len:0;goto out;
 bad:SetLastError(87);
 out:CAS(&control,0,1);
 if(!ok)return FALSE;
 return k_copy(ret,&n,4);
}
