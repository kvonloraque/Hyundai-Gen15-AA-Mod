/* HyundaiMuzyka: music library - folders, the play queue, MP3 facts and ID3 tags. */
#ifndef MUZ_LIB_H
#define MUZ_LIB_H
#include "muz_util.h"

/* ================= one MP3 file: where the audio is, length, tags ================= */
typedef struct {
 DWORD data_start,data_end,len_ms,rate,chans,kbps,frames;
 WCHAR title[128],artist[128],album[128];
} TRACKINFO;
static BYTE ti_buf[65536];

static DWORD be32(const BYTE*p){return ((DWORD)p[0]<<24)|((DWORD)p[1]<<16)|((DWORD)p[2]<<8)|p[3];}
static DWORD syncsafe(const BYTE*p){return ((DWORD)(p[0]&127)<<21)|((DWORD)(p[1]&127)<<14)|((DWORD)(p[2]&127)<<7)|(p[3]&127);}
/* Old texts. Many programs write their own alphabet into a field that says "Latin-1": on a Polish record it was Windows-1250, and its l with a stroke (0xB3)
 * was shown as a small 3 (car, 2026-12-27). Valid UTF-8 is taken as such; a text with letters that Polish does not have (u with dots, e acute...) stays
 * Latin-1; anything else gets the Polish letters of Windows-1250 and, where they do not collide, of ISO-8859-2. */
enum {T_LATIN=0,T_UTF8=3,T_POLISH=4};
static DWORD id3_alphabet(const BYTE*p,DWORD n){                         /* p[0] is the encoding byte */
 DWORD i,k,c,multi=0;BOOL utf=TRUE,west=FALSE;
 for(i=1;i<n&&utf;){
  c=p[i++];k=c<0x80?0:c>=0xC2&&c<0xE0?1:c>=0xE0&&c<0xF0?2:c>=0xF0&&c<0xF5?3:9;if(k==9){utf=FALSE;break;}
  multi+=k;for(;k&&i<n&&p[i];k--)if((p[i++]&0xC0)!=0x80){utf=FALSE;break;}}      /* a field of ID3v1 may end in the middle of a letter */
 if(utf&&multi)return T_UTF8;
 for(i=1;i<n;i++){c=p[i];if(c>=0xC0&&c!=0xC6&&c!=0xCA&&c!=0xD1&&c!=0xD3&&c!=0xE6&&c!=0xEA&&c!=0xF1&&c!=0xF3)west=TRUE;}
 return west?T_LATIN:T_POLISH;
}
static DWORD old_char(DWORD c,DWORD alpha){                              /* 0 = nothing to show */
 static const WORD pl[][2]={{0xB9,0x105},{0xE6,0x107},{0xEA,0x119},{0xB3,0x142},{0xF1,0x144},{0x9C,0x15B},{0x9F,0x17A},{0xBF,0x17C},{0xA5,0x104},{0xC6,0x106},{0xCA,0x118},{0xA3,0x141},{0xD1,0x143},{0x8C,0x15A},{0x8F,0x179},{0xAF,0x17B},
  {0xB1,0x105},{0xB6,0x15B},{0xBC,0x17A},{0xA1,0x104},{0xA6,0x15A},{0xAC,0x179}},sign[][2]={{0x82,'\''},{0x84,'"'},{0x85,0x2026},{0x91,'\''},{0x92,'\''},{0x93,'"'},{0x94,'"'},{0x96,'-'},{0x97,'-'}};
 DWORD i;if(alpha==T_POLISH)for(i=0;i<COUNT(pl);i++)if(pl[i][0]==c)return pl[i][1];
 for(i=0;i<COUNT(sign);i++)if(sign[i][0]==c)return sign[i][1];
 return c<0xA0?0:c;
}
/* ID3 text (encoding byte first) -> UTF-16; control characters dropped, list separators become " / ". */
static void id3_text(const BYTE*p,DWORD n,WCHAR*out,DWORD max){
 DWORD o=0,i=1,enc,alpha=0;BOOL be=FALSE;
 out[0]=0;if(!n||max<2)return;enc=p[0];
 if(!enc){alpha=id3_alphabet(p,n);if(alpha==T_UTF8)enc=3;}
 if(enc==1&&n>=3){if(p[1]==0xFE&&p[2]==0xFF)be=TRUE;i=3;}
 if(enc==2)be=TRUE;
 while(i<n&&o+1<max){
  DWORD c;
  if(enc==1||enc==2){if(i+1>=n)break;c=be?((DWORD)p[i]<<8)|p[i+1]:((DWORD)p[i+1]<<8)|p[i];i+=2;
   if(c==0xFEFF||c==0xFFFE)continue;}
  else if(enc==3){c=p[i++];
   if(c>=0xC0&&c<0xE0&&i<n){c=((c&31)<<6)|(p[i++]&63);}
   else if(c>=0xE0&&c<0xF0&&i+1<n){c=((c&15)<<12)|((DWORD)(p[i]&63)<<6)|(p[i+1]&63);i+=2;}
   else if(c>=0xF0){c=L'?';while(i<n&&(p[i]&0xC0)==0x80)i++;}
   else if(c>=0x80)continue;}                                       /* a letter cut in the middle */
  else{c=p[i++];if(c>=0x80&&(c=old_char(c,alpha))==0)continue;}
  if(c==0){if(o&&o+4<max){wcpy(out+o,L" / ");o+=3;}continue;}       /* ID3v2.4 lists; a trailing 0 too, trimmed below */
  if(c<32)continue;
  out[o++]=(WCHAR)c;
 }
 out[o]=0;
 while(o>=3&&out[o-1]==L' '&&out[o-2]==L'/'&&out[o-3]==L' '){o-=3;out[o]=0;}
}
static void id3v2(const BYTE*t,DWORD n,TRACKINFO*ti){        /* t = the tag without its 10-byte header */
 DWORD ver=ti_buf[3],i=0;
 if(ti_buf[5]&0x40&&ver>=3&&n>=4){i=(ver==4?syncsafe(t):be32(t))+(ver==4?0:4);}   /* extended header */
 while(i+(ver==2?6:10)<=n){
  const BYTE*f=t+i;DWORD sz,hd=ver==2?6:10;WCHAR*dst=0;
  if(!f[0])break;
  sz=ver==2?((DWORD)f[3]<<16)|((DWORD)f[4]<<8)|f[5]:ver==4?syncsafe(f+4):be32(f+4);
  if(sz>n-i-hd)break;
  if(ver==2){if(f[0]=='T'&&f[1]=='T'&&f[2]=='2')dst=ti->title;else if(f[0]=='T'&&f[1]=='P'&&f[2]=='1')dst=ti->artist;else if(f[0]=='T'&&f[1]=='A'&&f[2]=='L')dst=ti->album;}
  else if(f[0]=='T'){
   if(f[1]=='I'&&f[2]=='T'&&f[3]=='2')dst=ti->title;
   else if(f[1]=='P'&&f[2]=='E'&&f[3]=='1')dst=ti->artist;
   else if(f[1]=='P'&&f[2]=='E'&&f[3]=='2'&&!ti->artist[0])dst=ti->artist;
   else if(f[1]=='A'&&f[2]=='L'&&f[3]=='B')dst=ti->album;
   if(ver>=3&&(f[9]&0x0C))dst=0;                                     /* compressed / encrypted frame */
  }
  if(dst)id3_text(f+hd,sz,dst,128);
  i+=hd+sz;
 }
}
static const DWORD br_tab[2][3][16]={
 {{0,32,64,96,128,160,192,224,256,288,320,352,384,416,448,0},{0,32,48,56,64,80,96,112,128,160,192,224,256,320,384,0},{0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0}},
 {{0,32,48,56,64,80,96,112,128,144,160,176,192,224,256,0},{0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0},{0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0}}};
static const DWORD sr_tab[3]={44100,48000,32000};
/* MPEG audio frame header at p: length of the frame in bytes, 0 = not a header. */
static DWORD mp3_frame(const BYTE*p,DWORD*rate,DWORD*kbps,DWORD*chans,DWORD*spf,BOOL*mpeg1){
 DWORD v,l,b,s,pad,r,k;
 if(p[0]!=0xFF||(p[1]&0xE0)!=0xE0)return 0;
 v=(p[1]>>3)&3;l=(p[1]>>1)&3;b=p[2]>>4;s=(p[2]>>2)&3;pad=(p[2]>>1)&1;
 if(v==1||l==0||b==0||b==15||s==3)return 0;
 r=sr_tab[s]>>(v==3?0:v==2?1:2);k=br_tab[v==3?0:1][3-l][b];
 if(rate)*rate=r;if(kbps)*kbps=k;if(chans)*chans=((p[3]>>6)==3)?1:2;if(mpeg1)*mpeg1=v==3;
 if(l==3){if(spf)*spf=384;return (12*k*1000/r+pad)*4;}
 if(spf)*spf=(l==1&&v!=3)?576:1152;
 return (l==1&&v!=3?72:144)*k*1000/r+pad;
}
static BOOL track_info(const WCHAR*path,TRACKINFO*ti){
 HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD size,n=0,i,len,spf=1152,tag;BOOL m1=TRUE;
 memset(ti,0,sizeof(*ti));
 if(h==INVALID_HANDLE_VALUE)return FALSE;
 size=GetFileSize(h,0);ti->data_end=size;
 if(ReadFile(h,ti_buf,10,&n,0)&&n==10&&ti_buf[0]=='I'&&ti_buf[1]=='D'&&ti_buf[2]=='3'&&ti_buf[3]>=2&&ti_buf[3]<=4){
  tag=syncsafe(ti_buf+6);ti->data_start=10+tag+((ti_buf[5]&0x10)?10:0);
  n=0;i=tag<sizeof(ti_buf)-16?tag:sizeof(ti_buf)-16;
  {static BYTE t[65536];if(ReadFile(h,t,i,&n,0)&&n==i&&!(ti_buf[5]&0x80))id3v2(t,n,ti);}
 }
 if(size>=128&&SetFilePointer(h,(LONG)(size-128),0,0)==size-128&&ReadFile(h,ti_buf,128,&n,0)&&n==128&&ti_buf[0]=='T'&&ti_buf[1]=='A'&&ti_buf[2]=='G'){
  ti->data_end=size-128;
  if(!ti->title[0]){BYTE x[32];x[0]=0;memcpy(x+1,ti_buf+3,30);id3_text(x,31,ti->title,128);}
  if(!ti->artist[0]){BYTE x[32];x[0]=0;memcpy(x+1,ti_buf+33,30);id3_text(x,31,ti->artist,128);}
  if(!ti->album[0]){BYTE x[32];x[0]=0;memcpy(x+1,ti_buf+63,30);id3_text(x,31,ti->album,128);}
  for(i=wlen(ti->title);i&&ti->title[i-1]==L' ';i--)ti->title[i-1]=0;
  for(i=wlen(ti->artist);i&&ti->artist[i-1]==L' ';i--)ti->artist[i-1]=0;
  for(i=wlen(ti->album);i&&ti->album[i-1]==L' ';i--)ti->album[i-1]=0;
 }
 /* the first audio frame, confirmed by the next one */
 n=0;
 if(ti->data_start<size&&SetFilePointer(h,(LONG)ti->data_start,0,0)==ti->data_start)ReadFile(h,ti_buf,16384,&n,0);
 CloseHandle(h);
 for(i=0;i+4<=n;i++){
  len=mp3_frame(ti_buf+i,&ti->rate,&ti->kbps,&ti->chans,&spf,&m1);
  if(len&&(i+len+4>n||mp3_frame(ti_buf+i+len,0,0,0,0,0)))break;
 }
 if(i+4>n)return FALSE;
 ti->data_start+=i;
 {const BYTE*f=ti_buf+i;DWORD side=m1?(ti->chans==1?17:32):(ti->chans==1?9:17);
  if(i+4+side+12<=n&&((f[4+side]=='X'&&f[5+side]=='i'&&f[6+side]=='n'&&f[7+side]=='g')||(f[4+side]=='I'&&f[5+side]=='n'&&f[6+side]=='f'&&f[7+side]=='o'))&&(be32(f+8+side)&1))
   ti->frames=be32(f+12+side);
  else if(i+4+32+18<=n&&f[36]=='V'&&f[37]=='B'&&f[38]=='R'&&f[39]=='I')ti->frames=be32(f+36+14);
 }
 if(ti->frames){DWORD s=ti->frames*spf;ti->len_ms=s/ti->rate*1000+s%ti->rate*1000/ti->rate;}
 else if(ti->kbps){DWORD b=ti->data_end-ti->data_start,u=ti->kbps*125;ti->len_ms=b/u*1000+b%u*1000/u;}
 return TRUE;
}
/* Name to show for a file: without folders and ".mp3". */
static void file_title(const WCHAR*path,WCHAR*out,DWORD max){
 const WCHAR*b=path;DWORD i,n;for(i=0;path[i];i++)if(path[i]==L'\\')b=path+i+1;
 wncpy(out,b,max);n=wlen(out);if(n>4&&wends(out,L".mp3"))out[n-4]=0;
}

/* ================= a folder on the screen ================= */
#define ENT_MAX 4000
#define POOL_MAX 262144
typedef struct {DWORD name;BYTE dir;} ENT;
static ENT ents[ENT_MAX];static DWORD n_ents;static WCHAR pool[POOL_MAX];static DWORD pool_used;
static int ent_cmp(const void*a,const void*b){
 const ENT*x=(const ENT*)a,*y=(const ENT*)b;
 if(x->dir!=y->dir)return x->dir?-1:1;
 return wnat(pool+x->name,pool+y->name);
}
static BOOL is_mp3(const WCHAR*n){return wends(n,L".mp3");}
/* Shell sorts (no qsort: it would call back into this program from coredll, fine on the radio but not in the tests). */
static void sort_ents(ENT*a,DWORD n){DWORD g,i,j;for(g=n/2;g;g/=2)for(i=g;i<n;i++){ENT t=a[i];for(j=i;j>=g&&ent_cmp(&a[j-g],&t)>0;j-=g)a[j]=a[j-g];a[j]=t;}}
static void sort_strs(WCHAR**a,DWORD n){DWORD g,i,j;for(g=n/2;g;g/=2)for(i=g;i<n;i++){WCHAR*t=a[i];for(j=i;j>=g&&wnat(a[j-g],t)>0;j-=g)a[j]=a[j-g];a[j]=t;}}
/* Lists dir (no trailing backslash): folders first, then MP3 files, both in natural order. */
static DWORD lib_list(const WCHAR*dir){
 WCHAR p[MAX_PATH+4];WIN32_FIND_DATAW f;HANDLE h;
 n_ents=0;pool_used=0;
 if(wlen(dir)>MAX_PATH-4)return 0;
 p[0]=0;wcat(p,dir);wcat(p,L"\\*");
 h=FindFirstFileW(p,&f);if(h==INVALID_HANDLE_VALUE)return 0;
 do{
  DWORD l=wlen(f.cFileName);BOOL d=(f.dwFileAttributes&0x10)!=0;
  if(f.cFileName[0]==L'.'||(f.dwFileAttributes&0x2))continue;      /* ".", "..", hidden */
  if(!d&&!is_mp3(f.cFileName))continue;
  if(n_ents>=ENT_MAX||pool_used+l+1>POOL_MAX)break;
  ents[n_ents].name=pool_used;ents[n_ents].dir=(BYTE)d;wcpy(pool+pool_used,f.cFileName);pool_used+=l+1;n_ents++;
 }while(FindNextFileW(h,&f));
 FindClose(h);
 sort_ents(ents,n_ents);
 return n_ents;
}

/* ================= the play queue: full paths of the files, in order ================= */
#define Q_MAX 20000
#define QPOOL_MAX 1572864
static DWORD q_off[Q_MAX],q_n;static WCHAR*q_pool;static DWORD q_used;
static DWORD q_order[Q_MAX];                 /* play order: identity, or shuffled */
static const WCHAR*q_path(DWORD i){return q_pool+q_off[i];}
static BOOL q_init(void){if(!q_pool)q_pool=(WCHAR*)malloc(QPOOL_MAX*sizeof(WCHAR));return q_pool!=0;}
static void q_clear(void){q_n=0;q_used=0;}
static BOOL q_add(const WCHAR*path){
 DWORD l=wlen(path);
 if(!q_pool||q_n>=Q_MAX||q_used+l+1>QPOOL_MAX)return FALSE;
 q_off[q_n]=q_used;wcpy(q_pool+q_used,path);q_used+=l+1;q_order[q_n]=q_n;q_n++;return TRUE;
}
/* Every MP3 under dir: its own files first, then the folders, each level in natural order; 8 levels at most. */
static void q_add_dir(const WCHAR*dir,DWORD depth){
 WCHAR p[MAX_PATH+4];WIN32_FIND_DATAW f;HANDLE h;WCHAR*buf;WCHAR**fl,**dl;DWORD nf=0,nd=0,used=0,i;
 const DWORD BUF=65536,MAXN=2000;
 if(depth>8||wlen(dir)>MAX_PATH-4)return;
 buf=(WCHAR*)malloc(BUF*sizeof(WCHAR));fl=(WCHAR**)malloc(MAXN*sizeof(WCHAR*));dl=(WCHAR**)malloc(MAXN*sizeof(WCHAR*));
 if(!buf||!fl||!dl){free(buf);free(fl);free(dl);return;}
 p[0]=0;wcat(p,dir);wcat(p,L"\\*");
 h=FindFirstFileW(p,&f);
 if(h!=INVALID_HANDLE_VALUE){
  do{DWORD l=wlen(f.cFileName);BOOL d=(f.dwFileAttributes&0x10)!=0;
   if(f.cFileName[0]==L'.'||(f.dwFileAttributes&0x2))continue;
   if(!d&&!is_mp3(f.cFileName))continue;
   if(used+l+1>BUF||(d?nd:nf)>=MAXN)break;
   wcpy(buf+used,f.cFileName);if(d)dl[nd++]=buf+used;else fl[nf++]=buf+used;used+=l+1;
  }while(FindNextFileW(h,&f));
  FindClose(h);
 }
 sort_strs(fl,nf);sort_strs(dl,nd);
 for(i=0;i<nf;i++){p[0]=0;wcat(p,dir);wcat(p,L"\\");if(wlen(p)+wlen(fl[i])<MAX_PATH){wcat(p,fl[i]);q_add(p);}}
 for(i=0;i<nd;i++){p[0]=0;wcat(p,dir);wcat(p,L"\\");if(wlen(p)+wlen(dl[i])<MAX_PATH){wcat(p,dl[i]);q_add_dir(p,depth+1);}}
 free(buf);free(fl);free(dl);
}
static DWORD rnd_state=0x2545F491UL;
static DWORD rnd(void){rnd_state^=rnd_state<<13;rnd_state^=rnd_state>>17;rnd_state^=rnd_state<<5;return rnd_state;}
/* Shuffle keeps "first" (an index into the queue) at the front of the order. */
static void q_shuffle(BOOL on,DWORD first){
 DWORD i;
 for(i=0;i<q_n;i++)q_order[i]=i;
 if(!on||q_n<2)return;
 rnd_state^=GetTickCount()|1;
 for(i=q_n-1;i>0;i--){DWORD j=rnd()%(i+1),t=q_order[i];q_order[i]=q_order[j];q_order[j]=t;}
 for(i=0;i<q_n;i++)if(q_order[i]==first){DWORD t=q_order[0];q_order[0]=q_order[i];q_order[i]=t;break;}
}
#endif
