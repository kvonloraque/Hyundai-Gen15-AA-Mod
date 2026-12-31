/* Drawing of the launcher's own screens (menu, status, choice of the look). Everything is composed in an 8-bit 800x480
 * buffer and shown with one SetDIBitsToDevice, texts on top. Colours: 0-97 background, then 26 for every look:
 * 0-15 button from top to bottom, 16 its edge, 17-24 highlighted button, 25 edge of the highlighted one.
 * With NAV_TLO the background and colours come from the look now in the radio (files of TloInstall.exe);
 * without them, or if a file can not be read, plain dark blue as the factory screens. */
#ifndef NAV_UI_H
#define NAV_UI_H
typedef struct {DWORD size;LONG w,h;WORD planes,bits;DWORD comp,image;LONG xp,yp;DWORD used,important;DWORD pal[256];} BMI8;
typedef struct {LONG height,width,esc,orient,weight;BYTE italic,under,strike,charset,outp,clip,quality,pitch;WCHAR face[32];} LOGFONT_;
_Static_assert(sizeof(BMI8)==1064&&sizeof(LOGFONT_)==92,"GDI ABI");
int SetDIBitsToDevice(HDC,int,int,DWORD,DWORD,int,int,UINT,UINT,const void*,const BMI8*,UINT);
HANDLE CreateFontIndirectW(const LOGFONT_*);HANDLE SelectObject(HDC,HANDLE);void*memcpy(void*,const void*,size_t);
#include "nav_ico.h"
#ifndef NOINLINE
#define NOINLINE __attribute__((noinline))
#endif
#define UW 800
#define UH 480
#define BG 98
#define SLOT 26
static _Alignas(16) BYTE ui_bg[UW*UH];static _Alignas(16) BYTE ui_cv[UW*UH];static BMI8 ui_bmi;static char ui_look;static HANDLE ui_font[3];   /* ui_look 0 = not loaded */
static const WCHAR ui_ids[]=L"ABCDE0";
static DWORD ui_slot(char look){DWORD i;for(i=0;i<5&&(char)ui_ids[i]!=look;i++);return i;}                /* unknown = factory */

static DWORD mix(DWORD a,DWORD b,DWORD k,DWORD n){                                                       /* a..b, step k of n */
 DWORD s,o=0;for(s=0;s<24;s+=8)o|=(((a>>s&255)*(n-k)+(b>>s&255)*k)/n)<<s;return o;
}
static void blue_scale(DWORD*l){                                                                          /* brightness -> colour */
 static const DWORD at[]={0,30,78,140,204,255},c[]={0x020612,0x0b1a3c,0x1c3c78,0x5c8fd4,0xb6d4f6,0xf2f8ff};DWORD i,k=0;
 for(i=0;i<256;i++){while(k<4&&i>at[k+1])k++;l[i]=mix(c[k],c[k+1],i-at[k],at[k+1]-at[k]);}
}
static void ui_colours(DWORD slot,const DWORD*l,BOOL flat){
 DWORD*p=ui_bmi.pal+BG+SLOT*slot,k;
 for(k=0;k<16;k++)p[k]=l[flat?22:78-k*50/15]&0xffffff;
 p[16]=l[flat?190:120]&0xffffff;for(k=0;k<8;k++)p[17+k]=l[flat?130:225-k*75/7]&0xffffff;p[25]=l[245]&0xffffff;
}
#ifdef NAV_TLO
static BOOL ui_read(char look,const WCHAR*tail,DWORD skip,void*a,DWORD na,void*b,DWORD nb){              /* exact size or nothing */
 WCHAR p[MAX_PATH];DWORD n=0,i;HANDLE h;BOOL ok;p[0]=0;wcat(p,OWN_DIR);wcat(p,L"\\Tlo\\");i=wlen(p);p[i]=(WCHAR)look;p[i+1]=0;wcat(p,tail);
 h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return FALSE;
 ok=GetFileSize(h,0)==skip+na+nb&&SetFilePointer(h,(LONG)skip,0,0)==skip&&ReadFile(h,a,na,&n,0)&&n==na&&(!nb||(ReadFile(h,b,nb,&n,0)&&n==nb));
 CloseHandle(h);return ok;
}
#endif
static void ui_load(void){
 static DWORD l[256];DWORD i,x,y;LOGFONT_ f;static const LONG px[3]={28,20,17};DWORD t0=GetTickCount();WCHAR s[64];
 memset(&ui_bmi,0,sizeof(ui_bmi));ui_bmi.size=40;ui_bmi.w=UW;ui_bmi.h=UH;ui_bmi.planes=1;ui_bmi.bits=8;ui_bmi.used=256;
 ui_look='0';
#ifdef NAV_TLO
 {HANDLE h=CreateFileW(L"\\Storage Card\\HyundaiNav\\Tlo\\wybor.txt",GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);char c=0;DWORD n=0;
  if(h!=INVALID_HANDLE_VALUE){if(ReadFile(h,&c,1,&n,0)&&n==1&&c>='A'&&c<='E')ui_look=c;CloseHandle(h);}}
 if(ui_look!='0'&&!ui_read(ui_look,L"_98.bmp",54,ui_bmi.pal,4*BG,ui_bg,sizeof(ui_bg)))ui_look='0';
 if(ui_look!='0')for(i=0;i<sizeof(ui_bg);i++)if(ui_bg[i]>=BG)ui_bg[i]=1;
#endif
 if(ui_look=='0'){
  for(i=0;i<BG;i++)ui_bmi.pal[i]=mix(0x0e2350,0x02050e,i,BG-1);
  static BYTE side[UW];for(x=0;x<UW;x++)side[x]=(BYTE)(x*27/(UW-1));
  for(y=0;y<UH;y++){BYTE*o=ui_bg+(UH-1-y)*UW;DWORD v=y*70/(UH-1);for(x=0;x<UW;x++)o[x]=(BYTE)(v+side[x]);}
 }
 for(i=0;i<6;i++){
  blue_scale(l);
#ifdef NAV_TLO
  if(i<5&&!ui_read((char)ui_ids[i],L".lut",0,l,sizeof(l),0,0))blue_scale(l);
#endif
  ui_colours(i,l,i==4);
 }
 for(i=0;i<3;i++)if(!ui_font[i]){                                /* the radio's own face, asked for as its own screens do; until a test version HDB, which nothing loads, so Windows CE took Tahoma */
  memset(&f,0,sizeof(f));f.height=-px[i];f.weight=400;f.outp=1;f.clip=2;f.quality=4;f.pitch=2;wcpy(f.face,L"HDR");ui_font[i]=CreateFontIndirectW(&f);}
 s[0]=0;wcat(s,L"Menu look ");i=wlen(s);s[i]=(WCHAR)ui_look;s[i+1]=0;wcat(s,L", loaded in ms: ");wdec(s,GetTickCount()-t0);note(s);
}
static void ui_begin(void){if(!ui_look)ui_load();memcpy(ui_cv,ui_bg,sizeof(ui_cv));}
/* Rounded button: kind 0 = normal, 1 = highlighted, 2 = normal with a bright edge; edge in pixels. */
static void ui_tile(const RECT*r,DWORD slot,int kind,LONG edge){
 static const BYTE in[10]={7,5,3,2,2,1,1,0,0,0};LONG h=r->bottom-r->top,y,q,x,a,b,v;BYTE base=(BYTE)(BG+SLOT*slot),c,e;
 for(y=0;y<h;y++){BYTE*o=ui_cv+(UH-1-r->top-y)*UW;
  q=y<h-1-y?y:h-1-y;a=q<10&&slot!=4?in[q]:0;b=r->right-a;c=(BYTE)(base+(kind?25:16));
  for(x=r->left+a;x<b;x++)o[x]=c;
  q-=edge;if(q<0)continue;
  a=edge+(q<10&&slot!=4?in[q]:0);b=r->right-a;
  v=(LONG)((DWORD)y*(kind==1?32:64)/(DWORD)h);c=(BYTE)((v+(y&1?3:0))>>2);e=(BYTE)((v+(y&1?1:2))>>2);              /* shades mixed in a 2x2 pattern, no visible steps */
  if(c>(kind==1?7:15))c=(BYTE)(kind==1?7:15);
  if(e>(kind==1?7:15))e=(BYTE)(kind==1?7:15);
  c=(BYTE)(c+base+(kind==1?17:0));e=(BYTE)(e+base+(kind==1?17:0));
  for(x=r->left+a;x<b;x++)o[x]=x&1?e:c;
 }
}
/* An icon of nav_ico.h, 64 or (half) 32 pixels high: the accent colour of the look, dark on a highlighted button (kind 1). */
NOINLINE static void ui_icon(LONG l,LONG t,const BYTE*p,DWORD half,DWORD slot,int kind){
 static BYTE m[64*64];static const BYTE on[3][3]={{16,24,17},{16,5,15},{16,16,16}};DWORD i=0,n,v,x,y;BYTE*o,base=(BYTE)(BG+SLOT*slot);const BYTE*c=on[kind==1?1:slot==4?2:0],*q;
 while(i<sizeof(m)){v=*p>>6;n=(*p++&63)+1;while(n--&&i<sizeof(m))m[i++]=(BYTE)v;}
 for(y=0;y<64U>>half;y++)for(o=ui_cv+(UH-1-t-(LONG)y)*UW+l,x=0;x<64U>>half;x++){
  q=m+(y<<half)*64+(x<<half);v=half?(q[0]+q[1]+q[64]+q[65]+2U)>>2:*q;if(v)o[x]=(BYTE)(base+c[v-1]);}
}
/* On / off, 60x30. */
NOINLINE static void ui_switch(LONG l,LONG t,DWORD slot,BOOL on){
 RECT r;r.left=l;r.top=t;r.right=l+60;r.bottom=t+30;ui_tile(&r,slot,on?1:0,2);
 r.left=on?l+34:l+4;r.right=r.left+22;r.top=t+4;r.bottom=t+26;ui_tile(&r,slot,on?0:1,2);
}
static void ui_show(HDC dc){                                    /* if it ever fails: white texts on black, as before */
 if(!SetDIBitsToDevice(dc,0,0,UW,UH,0,0,0,UH,ui_cv,&ui_bmi,0)){RECT r={0,0,UW,UH};HBRUSH b=CreateSolidBrush(0);if(b){FillRect(dc,&r,b);DeleteObject(b);}}
}
/* Text in the middle of a rectangle given by its top; size 0 large, 1 normal, 2 small; dark = on a highlighted button, 2 = in the accent colour. */
static void ui_text(HDC dc,LONG l,LONG t,LONG r,LONG b,const WCHAR*s,int size,BOOL dark,UINT how){
 how|=0x100;                                                       /* DT_NOCLIP: the height of the face differs */
 RECT q;DWORD c=ui_bmi.pal[BG+SLOT*ui_slot(ui_look)+(ui_look=='E'?25:17)];HANDLE old=ui_font[size]?SelectObject(dc,ui_font[size]):0;
 if(dark!=1){q.left=l+1;q.top=t+1;q.right=r+1;q.bottom=b+1;SetTextColor(dc,0);DrawTextW(dc,s,-1,&q,how);}
 q.left=l;q.top=t;q.right=r;q.bottom=b;SetTextColor(dc,!dark?0x00faf5f2:dark==1?0x001c1410:(c>>16&255)|(c&0xff00)|(c&255)<<16);DrawTextW(dc,s,-1,&q,how);
 if(old)SelectObject(dc,old);
}
/* Button texts: one line, or a large and a small one. */
NOINLINE static void ui_label(HDC dc,const RECT*r,const WCHAR*big,const WCHAR*small,BOOL dark){
 LONG m=(r->top+r->bottom)/2;
 if(!small){ui_text(dc,r->left,r->top,r->right,r->bottom,big,1,dark,0x25);return;}
 ui_text(dc,r->left,m-32,r->right,m+4,big,0,dark,0x25);ui_text(dc,r->left,m+6,r->right,m+30,small,2,dark,0x25);
}
#endif
