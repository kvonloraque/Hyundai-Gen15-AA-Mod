/* HyundaiTlo.exe, version 3 - writes a look (background, top bar, buttons, icons) into the radio's own graphics files.
 *
 * Painting in memory (version 2) can not be made clean: every screen program wipes the shared bitmap table of
 * CmnResImg.dll when it loads its first bitmap and goes on with its own copies. So the files themselves get the new
 * colours, same sizes and places: HMC70.bdb (HMC70.list: number, offset, size; plain 8-bit BMPs) and 17 PNG icons.
 *  - only colour tables of listed bitmaps, four whole pictures (800x480 background three times, 800x38 bar) and the
 *    icons are touched; never the lines of the rear camera (bitmaps 63-73);
 *  - first the originals of exactly these places go to Tlo\org.bin (checked: the whole file must be the factory one);
 *    every look is made from them, "0" writes them back;
 *  - the files are in use while the radio program runs: it is closed as by "Go Out", then they are written, read back
 *    and compared. While that lasts Tlo\zapis.txt exists (the launcher tells about an interrupted write).
 * Look E (green terminal) also draws the buttons and panels anew, from the originals.
 * Command line: A-E, 0 = factory. */
#include "windows.h"
#include "ui.h"
#include "tloctl.h"
#include "tlo_lista.h"
BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);HWND FindWindowW(const WCHAR*,const WCHAR*);void Sleep(DWORD);BOOL SetForegroundWindow(HWND);
HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const WCHAR*);void*MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);DWORD GetFileSize(HANDLE,DWORD*);BOOL DeleteFileW(const WCHAR*);BOOL MoveFileW(const WCHAR*,const WCHAR*);
void*memset(void*,int,size_t);
#include "skinpng.h"
#define BDB_SIZE 25427885UL
#define BDB_CRC 0xcb632a47UL            /* HMC70.bdb of 8.2.6 and 8.2.7 */
#define LIST_CRC 0x4098535eUL
#define CREATE_ALWAYS 2
#define ICONS 17
#define ICON_MAX 12000UL
static const struct {DWORD index,colors,w,h;const WCHAR*tail;} pic[4]={{530,98,800,480,L"_98.bmp"},{12,98,800,480,L"_98.bmp"},{968,62,800,480,L"_62.bmp"},{11,13,800,38,L"_b13.bmp"}};
static const WCHAR BDB[]=L"\\Storage Card\\System\\BMP\\HMC70\\HMC70.bdb",LIST[]=L"\\Storage Card\\System\\BMP\\HMC70\\HMC70.list",PNG[]=L"\\Storage Card\\System\\PNG\\HMC70\\",TLO[]=L"\\Storage Card\\HyundaiNav\\Tlo\\";
static const WCHAR*const icon[ICONS]={L"general\\last_destinations_button_focus.png",L"general\\navigation_last_5_cities_button_01_focus.png",L"general\\setting_bluetooth_devices_button_focus.png",
 L"media\\aux_main_icon.png",L"media\\aux_sub_icon.png",L"media\\bluetooth_main_icon.png",L"media\\bluetooth_sub_icon.png",L"media\\cd_mp3_main_icon_disk.png",L"media\\cd_mp3_sub_icon_disk.png",L"media\\ipod_main_icon.png",L"media\\ipod_sub_icon.png",
 L"media\\radio_fm_rds_main_icon_frequency.png",L"media\\radio_fm_rds_main_icon_radio.png",L"media\\radio_fm_rds_sub_icon_radio.png",L"media\\usb_main_icon.png",L"media\\usb_sub_icon.png",L"set\\setting_audio_setup_sound_cusor.png"};
static TLOCTL*ctl;static TLOCTL dummy;static WCHAR choice;static HWND win;static const WCHAR*line1=L"",*line2=L"";static BOOL finished,en;
#define TR(p,e) (en?(e):(p))                       /* English while HyundaiNav\english.txt exists, see HyundaiNav.c */
static struct {DWORD index,at,size;} list[COUNT_];
static DWORD lut[256];static BOOL has_lut;
static BYTE buf[384000+1024],cmp[384000+1024],png_new[PNG_RAW+128];

static void cat(WCHAR*d,const WCHAR*s){while(*d)d++;while((*d++=*s++)!=0);}
static void dec(WCHAR*d,DWORD n){WCHAR r[12];DWORD i=0;do{r[i++]=(WCHAR)(L'0'+n%10);n/=10;}while(n);while(*d)d++;while(i)*d++=r[--i];*d=0;}
static DWORD bad_at;                                                /* bitmap in work when a step failed */
/* Own log, Tlo\tlo_log.txt (ASCII, kept under 64 KB): the launcher is closed while the files are written. */
static void flog(const WCHAR*m){
 WCHAR p[64];HANDLE f;char b[120];DWORD n=0,k;const WCHAR*s=m;
 p[0]=0;cat(p,L"\\Storage Card\\HyundaiNav\\Tlo\\tlo_log.txt");
 f=CreateFileW(p,GENERIC_WRITE,0,0,4,FILE_ATTRIBUTE_NORMAL,0);if(f==INVALID_HANDLE_VALUE)return;
 if(GetFileSize(f,0)>65536){CloseHandle(f);f=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(f==INVALID_HANDLE_VALUE)return;}
 SetFilePointer(f,0,0,2);while(*s&&n<116){b[n++]=(char)(*s<128?*s:'?');s++;}b[n++]='\r';b[n++]='\n';WriteFile(f,b,n,&k,0);FlushFileBuffers(f);CloseHandle(f);
}
static void say(const WCHAR*s,DWORD a){
 WCHAR m[112];DWORD i;for(i=0;i<112;i++)m[i]=0;
 m[0]=choice;m[1]=L':';m[2]=L' ';cat(m,s);dec(m,a);flog(m);
 for(i=0;i<112;i++)ctl->msg[i]=m[i];
 ctl->seq++;Sleep(150);                                            /* the launcher copies it to its log */
}
static void show(const WCHAR*a,const WCHAR*b){line1=a;line2=b;InvalidateRect(win,0,TRUE);UpdateWindow(win);}
static void path(WCHAR*d,const WCHAR*a,const WCHAR*b){d[0]=0;cat(d,a);cat(d,b);}
static HANDLE open_(const WCHAR*p){return CreateFileW(p,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);}
static BOOL get(HANDLE f,DWORD at,void*d,DWORD n){DWORD k=0;return SetFilePointer(f,(LONG)at,0,0)==at&&ReadFile(f,d,n,&k,0)&&k==n;}
static BOOL put(HANDLE f,const void*d,DWORD n){DWORD k=0;return WriteFile(f,d,n,&k,0)&&k==n;}
static BOOL put_at(HANDLE f,DWORD at,const void*d,DWORD n){return SetFilePointer(f,(LONG)at,0,0)==at&&put(f,d,n);}
__attribute__((noinline)) static BOOL same(const BYTE*a,const BYTE*b,DWORD n){while(n--)if(*a++!=*b++)return FALSE;return TRUE;}
static void put32(BYTE*p,DWORD v){p[0]=(BYTE)v;p[1]=(BYTE)(v>>8);p[2]=(BYTE)(v>>16);p[3]=(BYTE)(v>>24);}
static DWORD get32(const BYTE*p){return p[0]|((DWORD)p[1]<<8)|((DWORD)p[2]<<16)|((DWORD)p[3]<<24);}
/* Blue tones -> the look's own scale, by brightness; white, grey, other colours and the transparent cyan stay. */
static DWORD recolor(DWORD c){
 DWORD b=c&255,g=(c>>8)&255,r=(c>>16)&255,mx=r>g?r:g,mn=r<g?r:g,s,k,o;
 if(b>mx)mx=b;
 if(b<mn)mn=b;
 if(r<8&&g>240&&b>240)return c;
 if(!mx||b<r||b*100<g*92)return c;
 s=(mx-mn)*1000/mx;if(s<=30)return c;
 k=(s-30)*256/90;if(k>256)k=256;
 o=lut[(77*r+133*g+46*b)>>8];
 b=(b*(256-k)+(o&255)*k)>>8;g=(g*(256-k)+((o>>8)&255)*k)>>8;r=(r*(256-k)+((o>>16)&255)*k)>>8;
 return b|(g<<8)|(r<<16);
}
/* Look E: one colour, by brightness only (black and the transparent colours stay). */
__attribute__((noinline)) static DWORD mono(DWORD c){
 DWORD b=c&255,g=(c>>8)&255,r=(c>>16)&255;
 if((r<8&&g>240&&b>240)||c==0x101000)return c;
 return lut[(77*r+133*g+46*b)>>8];
}
/* Look E: a button or panel becomes a flat box with a bright outline; its sign is taken over by brightness.
 * p: colour table (used entries) and pixels, replaced in place. Needs 12 colours. */
__attribute__((noinline)) static void flat(BYTE*p,DWORD used,DWORD w,DWORD h){
 static BYTE lum[256],key[256];static DWORD hist[256];DWORD i,x,y,st=(w+3)&~3UL,n=0,med,ring=0,rn=0,k;BOOL lit,hot;LONG v;BYTE*px=p+4*used,*o=cmp;
 for(i=0;i<256;i++)hist[i]=0;
 for(i=0;i<used;i++){DWORD c=get32(p+4*i);BYTE b=(BYTE)c,g=(BYTE)(c>>8),r=(BYTE)(c>>16);key[i]=r<8&&g>240&&b>240;lum[i]=(BYTE)((77UL*r+133UL*g+46UL*b)>>8);}
#define KEY(X,Y) ((X)<0||(Y)<0||(X)>=(LONG)w||(Y)>=(LONG)h||px[(Y)*(LONG)st+(X)]>=used||key[px[(Y)*(LONG)st+(X)]])
 for(y=6;y+6<h;y++)for(x=6;x+6<w;x++){i=px[y*st+x];if(i<used&&!key[i]){hist[lum[i]]++;n++;}}
 for(i=0,k=0;i<255&&k+hist[i]<=n/2;i++)k+=hist[i];
 med=i;lit=med>128;
 for(x=8;x+8<w;x++){i=px[3*st+x];if(i<used){ring+=lum[i];rn++;}}
 hot=!lit&&rn&&ring/rn>med+45;
 for(y=0;y<h;y++)for(x=0;x<st;x++){
  LONG X=(LONG)x,Y=(LONG)y;BYTE z;
  if(x>=w){o[y*st+x]=0;continue;}
  if(KEY(X,Y)){o[y*st+x]=0;continue;}
  if(KEY(X-2,Y)||KEY(X+2,Y)||KEY(X,Y-2)||KEY(X,Y+2)||KEY(X-1,Y-1)||KEY(X+1,Y-1)||KEY(X-1,Y+1)||KEY(X+1,Y+1)){o[y*st+x]=3;continue;}
  z=y%3?1:2;
  if(x>=6&&y>=6&&x+6<w&&y+6<h){v=lum[px[y*st+x]];v=lit?(LONG)med-v-40:v-(LONG)med-(y*4>=h*3?75:45);if(v>0){v=v/11+1;if(v>8)v=8;z=(BYTE)(3+v);}}
  o[y*st+x]=z;}
 for(i=0;i<st*h;i++)px[i]=o[i];
 for(i=0;i<used;i++)put32(p+4*i,0);
 put32(p,0x00ffff);
 if(lit){put32(p+4,0x199e57);put32(p+8,0x148247);put32(p+12,0x28ff8c);}
 else if(hot){put32(p+4,0x0c4a29);put32(p+8,0x0a3d22);put32(p+12,0x28ff8c);}
 else{put32(p+4,0x041a0e);put32(p+8,0x03150b);put32(p+12,0x20cc70);}
 for(i=1;i<=8;i++){                                     /* sign: from the body colour to nearly white, or to nearly black */
  DWORD a=get32(p+4),t=lit?0x020a06:0xd0ffe4,c=0,s;for(s=0;s<24;s+=8)c|=((((a>>s)&255)*(8-i)+((t>>s)&255)*i)/8)<<s;
  put32(p+4*(3+i),c);}
#undef KEY
}
static DWORD picture_of(DWORD i){DWORD k;for(k=0;k<4;k++)if(pic[k].index==i)return k;return 4;}
/* The bytes of bitmap i that a look changes: from offset 54 (colour table), n bytes. 0 = none. */
static DWORD part(DWORD i,const BYTE*h){
 DWORD k=picture_of(i),used,off=get32(h+10);
 if(h[0]!='B'||h[1]!='M'||get32(h+14)!=40||h[28]!=8||h[29]||get32(h+30))return 0;
 used=get32(h+46);if(!used)used=256;
 if(used>256||off!=54+4*used||off>=list[i].size)return 0;
 if(k<4)return used==pic[k].colors&&get32(h+18)==pic[k].w&&get32(h+22)==pic[k].h?4*used+pic[k].w*pic[k].h:0;
 if(!(tlo_flags[i]&1)||(i>=63&&i<=73))return 0;
 if((tlo_flags[i]&4)&&get32(h+18)<=800&&get32(h+22)<=480){used=4*used+((get32(h+18)+3)&~3UL)*get32(h+22);return 54+used<=list[i].size?used:0;}
 return 4*used;
}
static BOOL crc_file(const WCHAR*p,DWORD skip,DWORD*size,DWORD*crc){
 HANDLE f=open_(p);DWORD n,c=~0UL,left;if(f==INVALID_HANDLE_VALUE)return FALSE;
 *size=GetFileSize(f,0);if(*size<skip||SetFilePointer(f,(LONG)skip,0,0)!=skip){CloseHandle(f);return FALSE;}
 for(left=*size-skip;left;left-=n){n=left<sizeof(buf)?left:sizeof(buf);if(!get(f,*size-left,buf,n)){CloseHandle(f);return FALSE;}c=crc_add(c,buf,n);}
 CloseHandle(f);*crc=~c;return TRUE;
}
/* org.bin: "ORG1", CRC-32 of the rest; then for every bitmap with a part: number, n, n bytes; end mark; 17 icons: n, n bytes. */
static BOOL originals_good(void){
 WCHAR p[96];BYTE h[8];DWORD size,crc;HANDLE f;path(p,TLO,L"org.bin");f=open_(p);if(f==INVALID_HANDLE_VALUE)return FALSE;
 if(!get(f,0,h,8)||h[0]!='O'||h[1]!='R'||h[2]!='G'||h[3]!='1'){CloseHandle(f);return FALSE;}
 CloseHandle(f);return crc_file(p,8,&size,&crc)&&size>1000000&&crc==get32(h+4);
}
static DWORD originals_make(void){                                /* 0 = done */
 WCHAR p[96],q[160];HANDLE f,o,g;BYTE h[54],r[8];DWORD i,n,size,crc,parts=0;BOOL ok=TRUE;
 if(!crc_file(BDB,0,&size,&crc)||size!=BDB_SIZE||crc!=BDB_CRC)return 11;
 path(p,TLO,L"org.tmp");f=open_(BDB);if(f==INVALID_HANDLE_VALUE)return 12;
 o=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(o==INVALID_HANDLE_VALUE){CloseHandle(f);return 13;}
 crc=~0UL;r[0]='O';r[1]='R';r[2]='G';r[3]='1';put32(r+4,0);ok=put(o,r,8);
 for(i=0;i<COUNT_&&ok;i++){
  if(!get(f,list[i].at,h,54)){ok=FALSE;break;}
  n=part(i,h);if(!n)continue;
  put32(r,i);put32(r+4,n);ok=get(f,list[i].at+54,buf,n)&&put(o,r,8)&&put(o,buf,n);crc=crc_add(crc,r,8);crc=crc_add(crc,buf,n);parts++;
 }
 CloseHandle(f);put32(r,0xffffffffUL);if(ok)ok=put(o,r,4);
 crc=crc_add(crc,r,4);
 for(i=0;i<ICONS&&ok;i++){
  path(q,PNG,icon[i]);g=open_(q);if(g==INVALID_HANDLE_VALUE){ok=FALSE;break;}
  n=GetFileSize(g,0);ok=n>57&&n<=ICON_MAX&&get(g,0,buf,n);CloseHandle(g);if(!ok)break;
  put32(r,n);ok=put(o,r,4)&&put(o,buf,n);crc=crc_add(crc,r,4);crc=crc_add(crc,buf,n);
 }
 put32(r,~crc);if(ok)ok=put_at(o,4,r,4)&&FlushFileBuffers(o);
 CloseHandle(o);if(!ok||parts<700){DeleteFileW(p);return 14;}
 path(q,TLO,L"org.bin");DeleteFileW(q);if(!MoveFileW(p,q))return 15;
 return originals_good()?0:16;
}
/* What the part of bitmap i has to be: original bytes in buf -> the look. */
static BOOL dress(DWORD i,DWORD n,const BYTE*head){
 DWORD k=picture_of(i),x,used;WCHAR p[96],t[12];HANDLE f;BYTE h[54];BOOL ok;
 if(choice==L'0')return TRUE;
 if(k<4){
  t[0]=choice;t[1]=0;path(p,TLO,t);cat(p,pic[k].tail);f=open_(p);if(f==INVALID_HANDLE_VALUE)return FALSE;
  ok=GetFileSize(f,0)>=54+n&&get(f,0,h,54)&&h[0]=='B'&&h[1]=='M'&&h[28]==8&&get32(h+10)==54+4*pic[k].colors&&get32(h+18)==pic[k].w&&get32(h+22)==pic[k].h&&get(f,54,buf,n);
  CloseHandle(f);return ok;}
 used=get32(head+46);if(!used)used=256;
 if(choice==L'E'){
  if((tlo_flags[i]&4)&&n>4*used&&used>=12)flat(buf,used,get32(head+18),get32(head+22));
  else for(x=0;x<4*used;x+=4)put32(buf+x,mono(get32(buf+x)&0xffffff));
 }else if(has_lut)for(x=0;x<4*used;x+=4)put32(buf+x,recolor(get32(buf+x)&0xffffff)|(get32(buf+x)&0xff000000UL));
 return TRUE;
}
static BOOL look_files(void){
 WCHAR p[96],t[12];HANDLE f;DWORD k;has_lut=FALSE;if(choice==L'0')return TRUE;
 for(k=0;k<4;k++)if(!dress(pic[k].index,4*pic[k].colors+pic[k].w*pic[k].h,0))return FALSE;
 t[0]=choice;t[1]=0;path(p,TLO,t);cat(p,L".lut");f=open_(p);
 if(f==INVALID_HANDLE_VALUE)return FALSE;
 has_lut=get(f,0,lut,sizeof(lut));CloseHandle(f);return has_lut;
}
/* write=TRUE: writes, FALSE: compares. 0 = fine. */
static DWORD bitmaps(HANDLE bdb,BOOL write,DWORD*icons_at){
 WCHAR p[96];HANDLE o;BYTE r[8],h[54];DWORD at=8,i,n,e=0,last=0;path(p,TLO,L"org.bin");o=open_(p);if(o==INVALID_HANDLE_VALUE)return 21;
 for(;;){
  if(!get(o,at,r,4)){e=22;break;}
  i=get32(r);if(i==0xffffffffUL){*icons_at=at+4;break;}
  bad_at=i;
  if(!get(o,at+4,r,4)||i>=COUNT_||(last&&i<=last)){e=22;break;}
  n=get32(r);
  if(!get(bdb,list[i].at,h,54)||part(i,h)!=n||54+n>list[i].size){e=23;break;}       /* never outside the place it came from */
  if(!get(o,at+8,buf,n)){e=22;break;}
  if(!dress(i,n,h)){e=24;break;}
  if(write){if(!put_at(bdb,list[i].at+54,buf,n)){e=25;break;}}
  else if(!get(bdb,list[i].at+54,cmp,n)||!same(buf,cmp,n)){e=26;break;}
  last=i;at+=8+n;
 }
 CloseHandle(o);return e;
}
static DWORD icons(DWORD at){
 WCHAR p[96],q[160],t[168];HANDLE o,f;BYTE r[4];DWORD i,n,m,e=0;const BYTE*d;BOOL ok;path(p,TLO,L"org.bin");o=open_(p);if(o==INVALID_HANDLE_VALUE)return 31;
 for(i=0;i<ICONS&&!e;i++){
  if(!get(o,at,r,4)||(n=get32(r))>ICON_MAX||!get(o,at+4,buf,n)){e=32;break;}
  at+=4+n;d=buf;m=n;
  if(has_lut){m=png_recolor(buf,n,png_new,sizeof(png_new),choice==L'E'?mono:recolor);if(m)d=png_new;else{d=buf;m=n;say(L"icon kept as it was, number ",i);}}
  path(q,PNG,icon[i]);path(t,q,L".new");                             /* a new file first, then the old name */
  f=CreateFileW(t,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(f==INVALID_HANDLE_VALUE){e=33;break;}
  ok=put(f,d,m)&&FlushFileBuffers(f);CloseHandle(f);
  if(ok){f=open_(t);ok=f!=INVALID_HANDLE_VALUE&&GetFileSize(f,0)==m&&get(f,0,cmp,m)&&same(cmp,d,m);if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);}
  if(!ok){DeleteFileW(t);e=34;break;}
  if(!DeleteFileW(q)||!MoveFileW(t,q))e=35;
 }
 CloseHandle(o);return e;
}
static BOOL mark(const WCHAR*name,WCHAR c){WCHAR p[96];BYTE b=(BYTE)c;HANDLE f;BOOL ok;path(p,TLO,name);f=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(f==INVALID_HANDLE_VALUE)return FALSE;ok=put(f,&b,1)&&FlushFileBuffers(f);CloseHandle(f);return ok;}
static void unmark(const WCHAR*name){WCHAR p[96];path(p,TLO,name);DeleteFileW(p);}
static void end(DWORD e,const WCHAR*a,const WCHAR*b){
 ctl->error=e;ctl->ready=!e;if(e){say(L"FAILED, step ",e);if(e>=21&&e<=26)say(L"at bitmap ",bad_at);}
 finished=TRUE;show(a,b);
}
#define untouched TR(L"Pliki radia sa nienaruszone. Zrob zdjecie tego ekranu.\r\n\r\nDotknij, aby zamknac.",L"The files of the radio are unchanged. Take a photo of this screen.\r\n\r\nTouch to close.")
static void run(void){
 DWORD e,i,size,crc,at=0;HANDLE l,bdb=INVALID_HANDLE_VALUE;PROCESS_INFORMATION pi;
 ctl->error=0;ctl->ready=0;ctl->choice=choice;crc_init();say(L"start, version 3.1",0);
 /* Lisa copies the graphics library of the car's brand to System (DLL\HMC70, KMC70, HMC65, KMC65): only HMC70 (Hyundai,
  * 7 inch) reads HMC70.bdb. Elsewhere (e.g. Kia, user report 2026-12-20) only the launcher's own background changes. */
 if(!crc_file(L"\\Storage Card\\System\\CmnResImg.dll",0,&size,&crc)||size!=41984UL||crc!=0x6283dce7UL){
  say(L"radio screens use other graphics (not HMC70): only the menu background, CmnResImg.dll size ",size);
  if(choice==L'0')unmark(L"wybor.txt");else mark(L"wybor.txt",choice);
  end(0,TR(L"Na tym radiu zmieni sie tylko tlo menu Android Auto.",L"On this radio only the background of the Android Auto menu changes."),TR(L"Ekrany radia uzywaja innych grafik (np. w Kii) i nie sa jeszcze obslugiwane.\r\nPliki radia sa nienaruszone.\r\n\r\nDotknij, aby zamknac.",L"The radio screens use other graphics (e.g. in a Kia), not supported yet.\r\nThe files of the radio are unchanged.\r\n\r\nTouch to close."));return;}
 show(TR(L"Sprawdzam pliki radia...",L"Checking the files of the radio..."),TR(L"To potrwa kilkanascie sekund.",L"This takes some ten to twenty seconds."));
 l=open_(LIST);e=0;
 if(l==INVALID_HANDLE_VALUE||GetFileSize(l,0)!=4+sizeof(list)||!get(l,0,buf,4+sizeof(list))||~crc_add(~0UL,buf,4+sizeof(list))!=LIST_CRC)e=1;
 if(l!=INVALID_HANDLE_VALUE)CloseHandle(l);
 if(!e){const BYTE*s=buf+4;for(i=0;i<COUNT_;i++,s+=12){list[i].index=get32(s);list[i].at=get32(s+4);list[i].size=get32(s+8);if(list[i].index!=i||list[i].at+list[i].size>BDB_SIZE)e=2;}}
 if(!e&&!look_files())e=3;
 if(!e&&!originals_good()){show(TR(L"Zapisuje kopie oryginalnych grafik...",L"Saving a copy of the original graphics..."),TR(L"Za pierwszym razem trwa to dluzej.",L"The first time takes longer."));e=originals_make();if(!e)say(L"originals saved",0);}
 if(e){end(e,e==11?TR(L"Grafiki radia sa inne niz w wersji 8.2.6 / 8.2.7.",L"The graphics are not those of firmware 8.2.6 / 8.2.7."):TR(L"Nie mozna zmienic wygladu.",L"The look can not be changed."),untouched);return;}
 l=FindWindowW(L"LISA",0);
 if(l){
  show(TR(L"Zamykam ekrany radia...",L"Closing the radio screens..."),L"");
  if(CreateProcessW(L"\\Windows\\explorer.exe",0,0,0,FALSE,0,0,0,0,&pi)){CloseHandle(pi.thread);CloseHandle(pi.process);}
  PostMessageW(l,0x8064,(7UL<<16)|0x700AUL,0);                         /* as the service menu: close all applications */
 }
 for(i=0;i<80;i++){bdb=CreateFileW(BDB,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(bdb!=INVALID_HANDLE_VALUE)break;Sleep(500);}
 if(bdb==INVALID_HANDLE_VALUE){say(L"graphics file still in use, error ",GetLastError());end(4,TR(L"Plik grafik jest zajety.",L"The graphics file is in use."),untouched);return;}
 SetForegroundWindow(win);say(L"graphics file free after half seconds: ",i);
 show(TR(L"ZAPISUJE WYGLAD - NIE WYLACZAJ ZAPLONU",L"WRITING THE LOOK - DO NOT SWITCH OFF THE IGNITION"),TR(L"Potrwa to kilkanascie sekund.",L"This takes some ten to twenty seconds."));
 if(!mark(L"zapis.txt",choice)){CloseHandle(bdb);end(5,TR(L"Nie mozna zmienic wygladu.",L"The look can not be changed."),untouched);return;}
 for(i=0;i<2;i++){
  e=bitmaps(bdb,TRUE,&at);if(e)continue;
  if(!FlushFileBuffers(bdb)){e=27;continue;}
  e=bitmaps(bdb,FALSE,&at);if(!e)break;
 }
 CloseHandle(bdb);
 if(!e)e=icons(at);
 if(!e&&choice==L'0'&&(!crc_file(BDB,0,&size,&crc)||size!=BDB_SIZE||crc!=BDB_CRC))e=41;
 if(e){end(e,TR(L"Zapis nie zostal dokonczony.",L"Writing was not completed."),TR(L"Sprobuj jeszcze raz (Menu - Tlo) albo wybierz Fabryczny.\r\nZrob zdjecie tego ekranu.\r\n\r\nDotknij, aby zamknac.",L"Try again (Menu - Look) or choose Factory.\r\nTake a photo of this screen.\r\n\r\nTouch to close."));return;}
 if(choice==L'0')unmark(L"wybor.txt");else mark(L"wybor.txt",choice);
 unmark(L"zapis.txt");say(L"written and compared, look ",choice);
 end(0,TR(L"Gotowe. Zrestartuj teraz radio.",L"Done. Restart the radio now."),TR(L"Nowy wyglad bedzie widoczny po restarcie.\r\n\r\nDotknij, aby zamknac.",L"The new look appears after the restart.\r\n\r\nTouch to close."));
}
static LRESULT proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_PAINT){
  PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r={0,0,800,480},a={20,130,780,200},b={20,220,780,420};HBRUSH h=CreateSolidBrush(0x00301808);WCHAR t[16];
  if(h){FillRect(dc,&r,h);DeleteObject(h);}
  SetBkMode(dc,1);SetTextColor(dc,0x00ffffff);DrawTextW(dc,line1,-1,&a,0x11);DrawTextW(dc,line2,-1,&b,0x11);
  if(ctl->error){RECT c={20,430,780,470};t[0]=0;cat(t,TR(L"blad ",L"error "));dec(t,ctl->error);DrawTextW(dc,t,-1,&c,0x25);}
  EndPaint(w,&ps);return 0;}
 if(msg==WM_LBUTTONUP&&finished){DestroyWindow(w);return 0;}
 if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(w,msg,wp,lp);
}
void WINAPI DiagEntry(void){
 WNDCLASS wc;MSG m;const WCHAR*cl=GetCommandLineW();WCHAR c=cl?cl[0]:0;HANDLE h;
 if(FindWindowW(L"HyundaiTlo",0)||!((c>=L'A'&&c<=L'E')||c==L'0')){ExitProcess(0);return;}
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(TLOCTL),TLOCTL_NAME);ctl=h?(TLOCTL*)MapViewOfFile(h,2,0,0,0):0;if(!ctl)ctl=&dummy;
 h=open_(L"\\Storage Card\\HyundaiNav\\english.txt");if(h!=INVALID_HANDLE_VALUE){en=TRUE;CloseHandle(h);}
 choice=c;memset(&wc,0,sizeof(wc));wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=L"HyundaiTlo";
 if(!RegisterClassW(&wc)||!(win=CreateWindowExW(8,L"HyundaiTlo",L"HyundaiTlo",WS_POPUP|WS_VISIBLE,0,0,800,480,0,0,wc.instance,0))){ctl->error=6;say(L"no window",0);ExitProcess(1);return;}
 run();
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 ExitProcess(0);
}
