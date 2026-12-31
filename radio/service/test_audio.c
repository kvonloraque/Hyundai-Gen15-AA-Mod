/* audio103.c compiled for this PC with a sound device that runs on simulated time (test_audio.py).
 * test_audio <seconds> <mode 0/1> <file with late windows: "start_ms length_ms" per line> <event ms: other source, back, voice; 0 = none>
 * The device behaves as the radio's: pieces play one after another; when nothing is left it stops, and a start with less than two of its buffers (2 x 1088 frames
 * at 44.1 kHz) is reported, because then the radio clicks every 25 ms (CarPlay, test version). */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
static double now_ms=1000;static DWORD sim_tick(void){return (DWORD)now_ms;}
#define GetTickCount sim_tick
typedef struct{int used,dev,rate,ch;double end;int writes;}DEV;static DEV dv[64];static int dev_n;
typedef struct{WAVEHDR*h;double end;int d;}Q;static Q qu[256];static int qn;
static FILE*out;
static MMRESULT s_open(HWAVEOUT*h,UINT dev,const WAVEFORMATEX*w,DWORD_PTR a,DWORD_PTR b,DWORD f){(void)a;(void)b;(void)f;if(dev==1&&(w->nChannels!=1||(w->nSamplesPerSec!=44100&&w->nSamplesPerSec!=22050)))return 32;dv[dev_n].used=1;dv[dev_n].dev=dev;dv[dev_n].rate=w->nSamplesPerSec;dv[dev_n].ch=w->nChannels;dv[dev_n].end=0;*h=(HWAVEOUT)(size_t)(0x100+dev_n++);return 0;}
static MMRESULT s_prep(HWAVEOUT h,WAVEHDR*d,UINT n){(void)h;(void)n;if(d->dwFlags){printf("PREPARED TWICE\n");exit(3);}d->dwFlags=WHDR_PREPARED;return 0;}
static MMRESULT s_unprep(HWAVEOUT h,WAVEHDR*d,UINT n){(void)h;(void)n;if(!(d->dwFlags&WHDR_DONE)){printf("UNPREPARED WHILE PLAYING\n");exit(4);}d->dwFlags=0;return 0;}
static MMRESULT s_write(HWAVEOUT h,WAVEHDR*d,UINT n){
 DEV*v=&dv[(size_t)h-0x100];double t=v->end>now_ms?v->end:now_ms,len=1000.0*d->dwBufferLength/(v->rate*2*v->ch);short*s=(short*)d->lpData;int i,k=0,idx=-1,den=0;(void)n;
 if(v->end<=now_ms&&!v->dev&&len<2*1088*1000.0/44100)fprintf(out,"SHORT START %.1f ms at %.0f\n",len,now_ms);
 for(i=0;i<(int)d->dwBufferLength/2;i++)if(s[i]){k=1;break;}
 if(k&&!v->dev&&v->ch==2){for(i=0;i+3<(int)d->dwBufferLength/2;i+=2)if(s[i]==8000||s[i]==4000){den=8000/s[i];idx=s[i+1]*den/2;break;}}
 fprintf(out,"W %d %.1f %.1f %d %d %d\n",v->dev,t,t+len,k,idx,den);
 v->end=t+len;d->dwFlags|=WHDR_INQUEUE;qu[qn].h=d;qu[qn].d=(int)((size_t)h-0x100);qu[qn++].end=v->end;return 0;}
static void s_run(void){int i,j=0;for(i=0;i<qn;i++)if(qu[i].end<=now_ms){qu[i].h->dwFlags=WHDR_PREPARED|WHDR_DONE;}else qu[j++]=qu[i];qn=j;}
static MMRESULT s_reset(HWAVEOUT h){int i,j=0;for(i=0;i<qn;i++)if(qu[i].d==(int)((size_t)h-0x100))qu[i].h->dwFlags=WHDR_PREPARED|WHDR_DONE;else qu[j++]=qu[i];qn=j;dv[(size_t)h-0x100].end=0;return 0;}
static MMRESULT s_close(HWAVEOUT h){(void)h;return 0;}
#undef waveOutGetDevCaps
#undef WAVEOUTCAPS
#define WAVEOUTCAPS WAVEOUTCAPSW
#define waveOutOpen s_open
#define waveOutPrepareHeader s_prep
#define waveOutUnprepareHeader s_unprep
#define waveOutWrite s_write
#define waveOutReset s_reset
#define waveOutClose s_close
#define waveOutGetNumDevs() 0
#define waveOutGetDevCaps(a,b,c) 1
static HWND s_find(const WCHAR*a,const WCHAR*b){(void)a;(void)b;return (HWND)1;}
static BOOL s_post(HWND h,UINT m,WPARAM w,LPARAM l){(void)h;(void)l;if(m!=0x8321){printf("MESSAGE\n");exit(5);}fprintf(out,"LISA %x %.0f\n",(unsigned)w,now_ms);return TRUE;}
#define FindWindowW s_find
#define PostMessageW s_post
#include "navctl.h"
static NAVCTL ctl_;static NAVCTL*ctl=&ctl_;static DWORD sd_bt,aa_t0;static BYTE source[32]={5};
#define CreateFileMappingW(a,b,c,d,e,f) ((HANDLE)1)
#define MapViewOfFile(a,b,c,d,e) source
static void add(const WCHAR*s){fprintf(out,"%ls",s);}static void dec(DWORD v){fprintf(out,"%lu",v);}static void nl(void){fprintf(out,"\n");}
static void field(const WCHAR*s,DWORD v){fprintf(out,"%ls%lu\n",s,v);}static void hf(const WCHAR*s,DWORD v){fprintf(out,"%ls%lx\n",s,v);}static void checkpoint(void){}
static void mcopy(BYTE*d,const BYTE*s,DWORD n){memcpy(d,s,n);}
static BOOL sess_send(DWORD a,DWORD b,DWORD c,const BYTE*d,DWORD e){(void)a;(void)b;(void)c;(void)d;(void)e;return TRUE;}
static DWORD pf(BYTE*o,DWORD p,DWORD f,DWORD v){(void)o;(void)f;(void)v;return p;}static void mul64(DWORD a,DWORD b,DWORD*c,DWORD*d){(void)a;(void)b;*c=*d=0;}
#include AUDIO_FILE
int main(int n,char**a){
 static short m[4096],vo[2048];double end=1000+atof(a[1])*1000,from[4096],len[4096],at[3];int i,c=0,k=0,late,sent=0;FILE*f=fopen(a[3],"r");
 out=stdout;(void)n;for(i=0;i<3;i++)at[i]=1000+atof(a[4+i]);while(f&&c<4096&&fscanf(f,"%lf %lf",&from[c],&len[c])==2)from[c++]+=1000;if(f)fclose(f);
 ctl->want_visible=1;ctl->audio_mode=atoi(a[2]);aa_t0=1000;au_begin();for(i=0;i<2048;i++)vo[i]=(short)(i%50*100+100);
 for(;now_ms<end;now_ms+=2){                                       /* the session loop: about every 2 ms */
  s_run();ctl->muted=at[0]>1000&&now_ms>=at[0]&&now_ms<at[1];
  for(late=i=0;i<c;i++)if(now_ms>=from[i]&&now_ms<from[i]+len[i])late=1;
  while(!late&&1000+k*2048/48.0<=now_ms){for(i=0;i<4096;i+=2){m[i]=8000;m[i+1]=(short)(2*(k%16000)+0);}au_play(0,(BYTE*)m,8192);k++;}
  if(at[2]>1000&&now_ms>=at[2]&&sent<12&&now_ms>=at[2]+sent*128){au_play(1,(BYTE*)vo,4096);sent++;}
  au_tick();}
 fprintf(out,"SENT %d\n",k);au_end();return 0;}
