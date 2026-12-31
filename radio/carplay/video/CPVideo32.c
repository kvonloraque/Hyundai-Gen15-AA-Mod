/* CPVideo32.exe: obraz CarPlay dekodowany programowo (FFmpeg 2.8.22, LGPL) i rysowany przez uklad graficzny radia (ekran.h), a w zapasie przez GDI. Uzywany, gdy telefon wysle H.264 High,
 * ktorego fabryczny dekoder nie pokazuje. Klatki bierze z tej samej pamieci co odtwarzacz Android Auto (live103.h), dotyk oddaje ta sama droga.
 * Nic w radiu nie zmienia; raport w swoim folderze. */
#include "windows.h"
#include "ui.h"
#include "live103.h"
#include "navctl.h"
#include "../driver/cplive.h"
#include <libavcodec/avcodec.h>
#include <libavutil/log.h>
void*malloc(size_t);void free(void*);void Sleep(DWORD);HWND FindWindowW(const WCHAR*,const WCHAR*);BOOL PeekMessageW(MSG*,HWND,UINT,UINT,UINT);
HDC CreateCompatibleDC(HDC);HANDLE CreateDIBSection(HDC,const void*,UINT,void**,HANDLE,DWORD);HANDLE SelectObject(HDC,HANDLE);BOOL BitBlt(HDC,int,int,int,int,HDC,int,int,DWORD);
HANDLE GetCurrentThread_(void);BOOL SetThreadPriority(HANDLE,int);
#define W 800
#define H 480
#define THREAD ((HANDLE)0x41)                         /* GetCurrentThread w Windows CE */
#define CPL_WAKE L"HyundaiCPLinkWake"                 /* jak w driver/cplink.h: budzi program sesji, gdy jest dotyk */
HANDLE CreateEventW(void*,BOOL,BOOL,const WCHAR*);BOOL EventModify(HANDLE,DWORD);BOOL GetThreadTimes(HANDLE,DWORD*,DWORD*,DWORD*,DWORD*);HANDLE CreateThread(void*,DWORD,void*,void*,DWORD,DWORD*);
static HANDLE rep=INVALID_HANDLE_VALUE;static WCHAR path[MAX_PATH];static char line[256];static DWORD ln;
static LIVE*live;static HWND win,bar;static HDC mem;static WORD*bits;static volatile BOOL quit,down;static volatile DWORD redraw,ready;static HANDLE up;static NAVCTL*ctl;      /* ctl: starter radia; bez niego (test po Go Out) obraz zawsze widoczny */
static DWORD hold_t,hold_x,hold_y,hold_on,last_move;
static DWORD frames,shown,errors,dec_ms,dec_max,conv_ms,blit_ms,first,last,fast_n,width,height,fmt,lat_n[60],lat_sum[60],lat_max[60],skipped,dec_cpu,tiles,tiles_all;static HANDLE wake;static AVFrame*old;
void text(const char*x){while(*x&&ln<sizeof(line)-3)line[ln++]=*x++;}
static void num(DWORD v){char b[12];int i=11;b[11]=0;do{b[--i]=(char)('0'+v%10);v/=10;}while(v);text(b+i);}
static void nl(void){DWORD n;line[ln++]='\r';line[ln++]='\n';if(rep!=INVALID_HANDLE_VALUE){WriteFile(rep,line,ln,&n,0);FlushFileBuffers(rep);}ln=0;}
static void kv(const char*k,DWORD v){text(k);num(v);nl();}
static void hw_stop(void);
void fatal(const char*x){text("BLAD: ");text(x);nl();hw_stop();if(live)live->play_state=3;ExitProcess(4);for(;;)Sleep(1000);}
static void quiet(void*p,int level,const char*f,va_list a){(void)p;(void)level;(void)f;(void)a;}

/* YUV 4:2:0 (BT.601, zakres 16-235) -> RGB565, dwa wiersze i dwa piksele naraz; tablice z gory. */
static int ty[256],rv[256],gu[256],gv[256],bu[256];static BYTE clip8[1024];
static WORD r5[1024],g6[1024],b5[1024];
static void tables(void){int i;for(i=0;i<256;i++){ty[i]=(298*(i<16?0:i-16)+128)>>8;rv[i]=(409*(i-128))>>8;gu[i]=(100*(i-128))>>8;gv[i]=(208*(i-128))>>8;bu[i]=(516*(i-128))>>8;}
 for(i=0;i<1024;i++){int v=i-384;clip8[i]=(BYTE)(v<0?0:v>255?255:v);r5[i]=(WORD)((clip8[i]>>3)<<11);g6[i]=(WORD)((clip8[i]>>2)<<5);b5[i]=(WORD)(clip8[i]>>3);}}
static void convert(const AVFrame*f,int x0,int y0,int w,int h){int x,y;WORD*o=bits+(y0+((H-(f->height&~1))/2&~1))*W+x0+((W-(f->width&~1))/2&~1);
 for(y=0;y+1<h;y+=2){const BYTE*a=f->data[0]+(y0+y)*f->linesize[0]+x0,*b=a+f->linesize[0],*u=f->data[1]+(y0+y)/2*f->linesize[1]+x0/2,*v=f->data[2]+(y0+y)/2*f->linesize[2]+x0/2;WORD*p=o+y*W,*q=p+W;
  for(x=0;x+1<w;x+=2){int U=*u++,V=*v++;const WORD*r=r5+384+rv[V],*g=g6+384-gu[U]-gv[V],*c=b5+384+bu[U];int l=ty[a[0]],m=ty[a[1]];
   *(DWORD*)p=(DWORD)(r[l]|g[l]|c[l])|(DWORD)(r[m]|g[m]|c[m])<<16;l=ty[b[0]];m=ty[b[1]];*(DWORD*)q=(DWORD)(r[l]|g[l]|c[l])|(DWORD)(r[m]|g[m]|c[m])<<16;a+=2;b+=2;p+=2;q+=2;}}
}
static int same(const BYTE*a,int as,const BYTE*b,int bs,int w,int h){int x;for(;h--;a+=as,b+=bs)for(x=0;x<w;x+=4)if(*(const DWORD*)(a+x)!=*(const DWORD*)(b+x))return 0;return 1;}
static int unchanged(const AVFrame*f,int x,int y){int i;for(i=0;i<3;i++){int k=i?1:0,s=f->linesize[i],r=old->linesize[i];if(!same(f->data[i]+(y>>k)*s+(x>>k),s,old->data[i]+(y>>k)*r+(x>>k),r,16>>k,16>>k))return 0;}return 1;}
extern unsigned char ff_hy_moved[34][64];extern int ff_hy_all;      /* video/ff_radio.py: bloki ruszone od ostatniego pokazania */
static int near_moved(int x,int y){const unsigned char*m=&ff_hy_moved[y][x];return m[0]|m[1]|m[2]|m[64]|m[65]|m[66]|m[128]|m[129]|m[130];}      /* z sasiadami: filtr moze ruszyc ich brzegi */
/* Zamienia i rysuje tylko kwadraty 16x16 inne niz na ekranie (w nagraniu z auta srednio 30%). */
static void show(const AVFrame*f){
 static int l[H/16+1],r[H/16+1],ox,oy;int w=f->width&~1,h=f->height&~1,n=(h+15)/16,all=!old->data[0]||old->width!=f->width||old->height!=f->height,i,j,x;DWORD t=GetTickCount(),u;HDC dc;ox=(W-w)/2&~1;oy=(H-h)/2&~1;               /* mniejszy obraz bez ukladu graficznego: na srodku */
 for(i=0;i<n;i++){l[i]=W;r[i]=0;for(x=0;x<w;x+=16){int full=x+16<=w&&i*16+16<=h;tiles_all++;if(!all&&full&&((!ff_hy_all&&!near_moved(x/16,i))||unchanged(f,x,i*16)))continue;
  tiles++;convert(f,x,i*16,full?16:w-x<16?w-x:16,full?16:h-i*16<16?h-i*16:16);if(x<l[i])l[i]=x;r[i]=x+16>w?w:x+16;}}
 memset(ff_hy_moved,0,sizeof(ff_hy_moved));ff_hy_all=0;
 shown++;u=GetTickCount();conv_ms+=u-t;dc=GetDC(win);
 if(dc){if(all&&(w<W||h<H))BitBlt(dc,0,0,W,H,mem,0,0,0x00cc0020UL);for(i=0;i<n;i=j){j=i+1;if(!r[i])continue;while(j<n&&r[j]&&l[j]-l[i]<=48&&l[i]-l[j]<=48&&r[j]-r[i]<=48&&r[i]-r[j]<=48){if(l[j]<l[i])l[i]=l[j];if(r[j]>r[i])r[i]=r[j];j++;}
   BitBlt(dc,l[i]+ox,i*16+oy,r[i]-l[i],(j-i)*16>h-i*16?h-i*16:(j-i)*16,mem,l[i]+ox,i*16+oy,0x00cc0020UL);}
  ReleaseDC(win,dc);}
 blit_ms+=GetTickCount()-u;
}
#include "ekran.h"
/* Zaleglosc: jesli dalej w kolejce jest klatka kluczowa, wszystko przed nia jest juz niepotrzebne. */
static DWORD jump(LIVE*L){DWORD v=L->vr,w=L->vw,to=v,c=0,k=0;while(v!=w){DWORD pos=v%LIVE_VIDEO_BYTES,n=*(volatile DWORD*)(L->video+pos);if(n==LIVE_WRAP){v+=LIVE_VIDEO_BYTES-pos;continue;}if((*(volatile DWORD*)(L->video+pos+4)&1)&&c){to=v;k=c;}v+=live_pad(n);c++;}if(k)L->vr=to;return k;}
static DWORD cpu_ms(void){DWORD c[2],e[2],k[2],u[2];if(!GetThreadTimes(THREAD,c,e,k,u))return 0;return (((k[0]>>13)|(k[1]<<19))+((u[0]>>13)|(u[1]<<19)));}      /* jednostka 0,8192 ms */
static void touch(UINT m,LONG x,LONG y){DWORD now=GetTickCount(),a=m==0x201?0:m==0x202?1:2;
 if(m==0x201){hold_on=x<80&&y<80;hold_t=now;hold_x=(DWORD)x;hold_y=(DWORD)y;down=TRUE;}else if(m==0x202)hold_on=0;else if(hold_on&&((DWORD)(x-(LONG)hold_x+15)>30||(DWORD)(y-(LONG)hold_y+15)>30))hold_on=0;
 if(!live||!down)return;
 if(m==0x202)down=FALSE;
 if(m==0x200){if(now-last_move<30)return;last_move=now;}
 x=x<0?0:x>W-1?W-1:x;y=y<0?0:y>H-1?H-1:y;live_touch_put(live,a,(DWORD)x,(DWORD)y,now);if(wake)EventModify(wake,3);
}
/* Co 15 ms: chowanie obrazu, gdy starter pokazuje co innego (kamera, rozmowa, radio), i przytrzymany rog. Nie czeka na dekoder. */
static void tick(void){
 DWORD t=GetTickCount();
 if(quit||!live)return;
 if(ctl&&!ctl->want_visible){hw_hide();ShowWindow(win,0);live->closed_by=6;quit=TRUE;return;}
 if(hold_on&&t-hold_t>=(ctl?2000UL:5000UL)){hold_on=0;live->closed_by=5;live->play_state=2;hw_hide();ShowWindow(win,0);if(ctl)ctl->menu_player++;quit=TRUE;}
}
static LRESULT proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 if(m==0x201||m==0x202||(m==0x200&&(wp&1))){touch(m,(short)(DWORD)lp,(short)((DWORD)lp>>16));return 0;}
 if(m==WM_TIMER){tick();return 0;}
 if(m==WM_PAINT){PAINTSTRUCT ps;BeginPaint(w,&ps);if(hw_on)hw_paint(ps.hdc);EndPaint(w,&ps);redraw=1;return 0;}      /* nakladka: tylko kolor klucza; bez niej rysuje watek dekodera */
 if(m==WM_CLOSE){quit=TRUE;return 0;}
 return DefWindowProcW(w,m,wp,lp);
}
static BOOL screen(void);
/* Watek okna: dotyk trafia do sesji od razu, a nie dopiero po klatce (60-150 ms), i obraz znika natychmiast. */
static DWORD ui_thread(void*x){MSG m;(void)x;ready=screen()?1:2;EventModify(up,3);if(ready==2)return 1;SetTimer(win,1,15,0);while(GetMessageW(&m,0,0,0)>0)DispatchMessageW(&m);return 0;}
static BOOL window(void){HANDLE t;up=CreateEventW(0,FALSE,FALSE,0);t=CreateThread(0,0,(void*)ui_thread,0,0,0);if(!up||!t)return FALSE;CloseHandle(t);WaitForSingleObject(up,5000);return ready==1;}
static BOOL screen(void){
 WNDCLASS wc;BYTE*z=(BYTE*)&wc;DWORD i;HDC dc;static struct {DWORD size;LONG w,h;WORD planes,bpp;DWORD comp,img;LONG xp,yp;DWORD used,imp,mask[3];} bi={40,W,-H,1,16,3,W*H*2,0,0,0,0,{0xf800,0x7e0,0x1f}};void*p=0;HANDLE b;
 for(i=0;i<sizeof(wc);i++)z[i]=0;
 wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=L"CPVideo32";if(!RegisterClassW(&wc))return FALSE;
 win=CreateWindowExW(8,wc.name,L"CarPlay",WS_POPUP|WS_VISIBLE,0,0,W,H,0,0,wc.instance,0);if(!win)return FALSE;
 bar=FindWindowW(L"HHTaskBar",0);if(bar)ShowWindow(bar,0);
 SetWindowPos(win,(HWND)-1,0,0,0,0,3);UpdateWindow(win);
 dc=GetDC(win);if(!dc)return FALSE;
 kv("bitow na piksel ekranu ",(DWORD)GetDeviceCaps(dc,BITSPIXEL));mem=CreateCompatibleDC(dc);b=CreateDIBSection(dc,&bi,0,&p,0,0);ReleaseDC(win,dc);
 if(!mem||!b||!p){kv("CreateDIBSection blad ",GetLastError());return FALSE;}
 SelectObject(mem,b);bits=p;for(i=0;i<W*H;i++)bits[i]=0;
 return TRUE;
}
static void report(void){DWORD n;
 kv("klatek zdekodowanych ",frames);kv("klatek pokazanych ",shown);kv("bledow dekodera ",errors);kv("szerokosc ",width);kv("wysokosc ",height);kv("format ",fmt);
 kv("czas od pierwszej do ostatniej ms ",last-first);kv("dekodowanie razem ms ",dec_ms);kv("dekodowanie najdluzsze ms ",dec_max);kv("zamiana kolorow razem ms ",conv_ms);kv("rysowanie razem ms ",blit_ms);kv("klatek z zalegloscia ponad 60 KB ",fast_n);kv("klatek pominietych (przeskok do kluczowej) ",skipped);kv("dekodowanie, sam procesor ms ",dec_cpu*512/625);if(tiles_all)kv("zmienionych kwadratow, procent ",tiles/(tiles_all/100+1));
 for(n=0;n<60;n++)if(lat_n[n]){text("sekundy ");num(n*5);text(": pokazanych ");num(lat_n[n]);text(", od odbioru do ekranu ms srednio ");num(lat_sum[n]/lat_n[n]);text(" najwiecej ");num(lat_max[n]);nl();}
 if(frames)kv("srednio dekodowanie jednej klatki, setne ms ",dec_ms*100/frames);
}
void DiagEntry(void){
 DWORD n=GetModuleFileNameW(0,path,MAX_PATH),i,b=0,flags,t,shown_t=0,beat;HANDLE map;const BYTE*src;AVCodec*codec;AVCodecContext*c;AVFrame*f;static BYTE au[1048576+64];BOOL pending=FALSE;static const WCHAR name[]=L"CPVideo32.txt";
 for(i=0;i<n;i++)if(path[i]=='\\')b=i+1;
 for(i=0;i<sizeof(name)/2;i++)path[b+i]=name[i];
 rep=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,0,2,FILE_ATTRIBUTE_NORMAL,0);text("CPVideo32: dekodowanie programowe, FFmpeg 2.8.22 (LGPL)");nl();
 map=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(LIVE),CP_LIVE_NAME);live=map?(LIVE*)MapViewOfFile(map,LIVE_FILE_MAP_WRITE,0,0,0):0;
 if(!live||live->magic!=LIVE_MAGIC||live->version!=LIVE_VERSION||live->size!=sizeof(LIVE)){live=0;text("brak pamieci sesji");nl();ExitProcess(2);return;}
 map=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(NAVCTL),CP_CTL_NAME);ctl=map?(NAVCTL*)MapViewOfFile(map,LIVE_FILE_MAP_WRITE,0,0,0):0;if(ctl&&ctl->magic!=NAVCTL_MAGIC)ctl=0;
 live->play_beat=GetTickCount();live->play_state=1;tables();if(!window()){text("okno sie nie otworzylo");nl();live->play_state=3;ExitProcess(3);return;}
 av_log_set_callback(quiet);avcodec_register_all();codec=avcodec_find_decoder(AV_CODEC_ID_H264);c=codec?avcodec_alloc_context3(codec):0;f=av_frame_alloc();old=av_frame_alloc();wake=CreateEventW(0,FALSE,FALSE,CPL_WAKE);
 if(!c||!f||!old)fatal("dekoder");
 c->thread_count=1;c->refcounted_frames=1;c->flags|=CODEC_FLAG_LOW_DELAY;c->flags2|=CODEC_FLAG2_SHOW_ALL;if(avcodec_open2(c,codec,0)<0)fatal("avcodec_open2");
 text("dekoder gotowy");nl();if(live->geometry==3){text("rysowanie zwykle, wybrane w menu");nl();}
 else live->geometry=hw_init()&&hw_scale?2:3;      /* dla uslugi: 2 = skalowanie sprzetowe dziala, 3 = nie (albo z menu) */
 if(ctl)SetThreadPriority(THREAD,4);      /* przy dzialajacym radiu ponizej jego programow; siec i okno maja wyzszy i pracuja krotko */
 for(;!quit;){
  t=GetTickCount();live->play_beat=t;beat=live->diag_beat;
  if(live->diag_state==2){live->closed_by=2;break;}
  if(live_silent(t,beat,15000)){live->closed_by=3;break;}
  skipped+=jump(live);live->reserved[4]=skipped;n=live_peek(live,&src,&flags);
  if(n){AVPacket p;int got=0,r;DWORD lag;
   if(n>sizeof(au)-64){live_next(live,n);errors++;continue;}
   memcpy(au,src,n);memset(au+n,0,64);
   live_next(live,n);lag=live->vw-live->vr;if(lag>60000)fast_n++;                   /* filtr zawsze wlaczony: przy tej jakosci prawie nic nie kosztuje, a bez niego zostaja plamy */
   av_init_packet(&p);p.data=au;p.size=(int)n;pending=FALSE;av_frame_unref(f);i=cpu_ms();t=GetTickCount();r=avcodec_decode_video2(c,f,&got,&p);t=GetTickCount()-t;dec_cpu+=cpu_ms()-i;dec_ms+=t;live->reserved[1]=dec_ms;live->reserved[5]=dec_cpu*512/625;if(t>dec_max)dec_max=t;
   if(r<0)errors++;
   live->au_fed++;last=live->last_feed_tick=GetTickCount();if(!first){first=last;live->first_feed_tick=first;}
   if(got){frames++;width=(DWORD)f->width;height=(DWORD)f->height;fmt=(DWORD)f->format;if((f->format!=AV_PIX_FMT_YUV420P&&f->format!=AV_PIX_FMT_YUVJ420P)||f->width>W||f->height>H||f->width<2)fatal("nieobslugiwany obraz");pending=TRUE;}
  }
  if(redraw&&shown&&!quit&&!hw_on){HDC dc=GetDC(win);redraw=0;if(dc){BitBlt(dc,0,0,W,H,mem,0,0,0x00cc0020UL);ReleaseDC(win,dc);}}
  t=GetTickCount();
  if(pending&&!quit&&(live->vr==live->vw||t-shown_t>=66||live->au_written-live->au_fed-skipped<=3)){if(hw_on&&!hw_frame(f)){hw_stop();live->geometry=3;ff_hy_all=1;av_frame_unref(old);}
   if(!hw_on)show(f);
   {DWORD k=(GetTickCount()-first)/5000,z=((GetTickCount()<<1)-(flags&~1UL))>>1;if(k<60){lat_n[k]++;lat_sum[k]+=z;if(z>lat_max[k])lat_max[k]=z;}}av_frame_unref(old);av_frame_move_ref(old,f);shown_t=GetTickCount();pending=FALSE;live->reserved[0]=shown;live->reserved[2]=conv_ms;live->reserved[3]=blit_ms;}
  if(!n)Sleep(3);
 }
 if(hw_n){DWORD n_=hw_n,m_=hw_ms;hw_stop();kv("uklad graficzny, klatek ",n_);kv("  razem ms ",m_);kv("  najdluzej ms ",hw_max);kv("  czekanie na uklad razem ms ",hw_late);}else hw_stop();
 kv("powod zamkniecia (2 koniec sesji, 3 sesja milczy, 5 przytrzymany rog) ",live->closed_by);report();if(bar)ShowWindow(bar,5);
 ShowWindow(win,0);text("KONIEC");nl();CloseHandle(rep);ExitProcess(0);
}
