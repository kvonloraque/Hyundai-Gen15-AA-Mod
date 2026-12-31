/* HyundaiMuzyka: playback engine - libmad decodes in its own thread, waveOut device 0 plays (the output heard while
 * the radio's source is Bluetooth, as Android Auto's music in sound mode A). The main thread gives orders through a
 * few variables, each with one writer; the engine reports track changes with a posted message. 32-bit arithmetic
 * only (the radio build has no 64-bit division helpers). */
#ifndef MUZ_AUDIO_H
#define MUZ_AUDIO_H
#include "muz_lib.h"
#include "mad_unity.c"

typedef void*HWAVEOUT;
typedef struct {WORD wFormatTag,nChannels;DWORD nSamplesPerSec,nAvgBytesPerSec;WORD nBlockAlign,wBitsPerSample,cbSize;} WAVEFORMATEX;
typedef struct wavehdr_ {char*lpData;DWORD dwBufferLength,dwBytesRecorded,dwUser,dwFlags,dwLoops;struct wavehdr_*lpNext;DWORD reserved;} WAVEHDR;
_Static_assert(sizeof(WAVEHDR)==32,"WAVEHDR");
UINT waveOutOpen(HWAVEOUT*,UINT,const WAVEFORMATEX*,DWORD,DWORD,DWORD);UINT waveOutClose(HWAVEOUT);
UINT waveOutPrepareHeader(HWAVEOUT,WAVEHDR*,UINT);UINT waveOutUnprepareHeader(HWAVEOUT,WAVEHDR*,UINT);
UINT waveOutWrite(HWAVEOUT,WAVEHDR*,UINT);UINT waveOutReset(HWAVEOUT);UINT waveOutPause(HWAVEOUT);UINT waveOutRestart(HWAVEOUT);
#define WHDR_DONE 1
#define MUZ_WAVE_DEVICE 0

#define AO_SLOTS 12
#define AO_FRAMES 4608                         /* stereo frames per block (a whole number of MP3 frames): ~0.1 s, ~1.2 s queued */
#define WM_MUZ_TRACK (WM_APP+1)                /* wParam: 1 = the next file started, 2 = end (no next file), 3 = this file not playable, 4 = the next file not playable; lParam = order number */
enum {E_IDLE,E_PLAY,E_PAUSE};

/* ---- orders (main thread writes) ---- */
static volatile DWORD o_seq;                   /* +1 = new order in o_kind/o_path/o_pos */
static volatile DWORD o_kind;                  /* 1 = play o_path from o_pos ms, 2 = stop */
static WCHAR o_path[MAX_PATH];static volatile DWORD o_pos;
static volatile DWORD o_pause;                 /* 1 = paused */
static volatile DWORD n_gen,n_ok;              /* the next file, taken at the end of the current one */
static WCHAR n_path[MAX_PATH];
static volatile DWORD o_quit;
static volatile DWORD o_gain;                  /* 0 = as recorded, else volume * 256 (from the launcher's sound screen) */
/* ---- state (engine writes) ---- */
static volatile DWORD e_state,e_pos_ms,e_len_ms,e_rate,e_seq_done;
static volatile DWORD e_load_ms,e_audio_ms,e_worst,e_underruns;     /* decode time vs. music decoded, for the log */
static WCHAR e_path[MAX_PATH];static TRACKINFO e_info;
static HWND e_wnd;

#define IN_BYTES 32768
static BYTE in_buf[IN_BYTES+MAD_BUFFER_GUARD];
static struct mad_stream ms_;static struct mad_frame mf_;static struct mad_synth my_;static BOOL mad_ready;
static HANDLE e_file=INVALID_HANDLE_VALUE;static DWORD e_eof,e_base_ms,e_done,e_skip,e_frames_ok;
static HWAVEOUT ao;static WAVEHDR ao_hdr[AO_SLOTS];static short*ao_buf[AO_SLOTS];static DWORD ao_next,ao_rate,ao_fill,ao_paused;

static DWORD samples_ms(DWORD n,DWORD rate){return rate?n/rate*1000+n%rate*1000/rate:0;}
/* a*b/c without 64-bit division: c is brought under 65536 first (precision ~1/65536 is plenty for a jump in a file). */
static DWORD muldiv(DWORD a,DWORD b,DWORD c){while(c>65535){c>>=1;b>>=1;}if(!c)return 0;return a/c*b+a%c*b/c;}
static short e_scale(mad_fixed_t s){
 s+=(1L<<(MAD_F_FRACBITS-16));
 if(s>=MAD_F_ONE)s=MAD_F_ONE-1;else if(s<-MAD_F_ONE)s=-MAD_F_ONE;
 return (short)(s>>(MAD_F_FRACBITS+1-16));
}

static short e_vol(short s){DWORD g=o_gain;long v;if(!g)return s;v=(long)s*(long)g>>8;return (short)(v>32767?32767:v<-32768?-32768:v);}

/* ---- output ---- */
static void ao_drop(void){                     /* forget everything queued (jump, another file) */
 DWORD i;if(!ao)return;
 waveOutReset(ao);
 for(i=0;i<AO_SLOTS;i++){if(ao_hdr[i].dwFlags)waveOutUnprepareHeader(ao,&ao_hdr[i],sizeof(WAVEHDR));ao_hdr[i].dwFlags=0;}
 ao_next=0;ao_fill=0;
 if(ao_paused){waveOutRestart(ao);ao_paused=0;}
}
static void ao_close(void){if(!ao)return;ao_drop();waveOutClose(ao);ao=0;}
static BOOL ao_open(DWORD rate){
 WAVEFORMATEX w;DWORD i,rc;
 if(ao&&ao_rate==rate)return TRUE;
 ao_close();
 for(i=0;i<AO_SLOTS;i++)if(!ao_buf[i]&&!(ao_buf[i]=(short*)malloc(AO_FRAMES*4)))return FALSE;
 w.wFormatTag=1;w.nChannels=2;w.nSamplesPerSec=rate;w.wBitsPerSample=16;w.nBlockAlign=4;w.nAvgBytesPerSec=rate*4;w.cbSize=0;
 rc=waveOutOpen(&ao,MUZ_WAVE_DEVICE,&w,0,0,0);
 if(rc||!ao){ao=0;noten(L"Sound: waveOutOpen failed, result ",rc);return FALSE;}
 ao_rate=rate;ao_next=0;ao_fill=0;ao_paused=0;memset(ao_hdr,0,sizeof(ao_hdr));
 noten(L"Sound: wave device 0 open, Hz ",rate);return TRUE;
}
static BOOL ao_slot_free(void){DWORD f=ao_hdr[ao_next].dwFlags;return !f||(f&WHDR_DONE);}
static DWORD ao_queued(void){DWORD i,n=0;for(i=0;i<AO_SLOTS;i++)if(ao_hdr[i].dwFlags&&!(ao_hdr[i].dwFlags&WHDR_DONE))n++;return n;}
static void ao_submit(void){
 WAVEHDR*h;
 if(!ao||!ao_fill)return;
 h=&ao_hdr[ao_next];
 if(h->dwFlags)waveOutUnprepareHeader(ao,h,sizeof(*h));
 memset(h,0,sizeof(*h));h->lpData=(char*)ao_buf[ao_next];h->dwBufferLength=ao_fill*4;
 if(!waveOutPrepareHeader(ao,h,sizeof(*h))&&!waveOutWrite(ao,h,sizeof(*h)))ao_next=(ao_next+1)%AO_SLOTS;else h->dwFlags=0;
 ao_fill=0;
}

/* ---- input ---- */
static void e_close_file(void){if(e_file!=INVALID_HANDLE_VALUE)CloseHandle(e_file);e_file=INVALID_HANDLE_VALUE;}
static void e_reset_decoder(void){
 if(mad_ready){mad_synth_finish(&my_);mad_frame_finish(&mf_);mad_stream_finish(&ms_);}
 mad_stream_init(&ms_);mad_frame_init(&mf_);mad_synth_init(&my_);mad_ready=TRUE;e_eof=0;
}
/* Opens path at pos ms (by the proportion of the audio data). FALSE = not playable. */
static BOOL e_open(const WCHAR*path,DWORD pos){
 DWORD off;
 e_close_file();
 if(!track_info(path,&e_info)){note2(L"Not playable (no MP3 frames):",path);return FALSE;}
 e_file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(e_file==INVALID_HANDLE_VALUE){note2(L"Cannot open:",path);return FALSE;}
 if(!e_info.len_ms||pos>=e_info.len_ms)pos=0;
 off=e_info.data_start+muldiv(e_info.data_end-e_info.data_start,pos,e_info.len_ms);
 SetFilePointer(e_file,(LONG)off,0,0);
 e_reset_decoder();wncpy(e_path,path,MAX_PATH);
 e_len_ms=e_info.len_ms;e_base_ms=pos;e_pos_ms=pos;e_done=0;e_skip=pos?2:0;e_rate=e_info.rate;e_frames_ok=0;
 return TRUE;
}
/* Moves the undecoded rest to the front and reads more; FALSE = nothing left. */
static BOOL e_refill(void){
 DWORD keep=0,n=0,want,pos;
 if(e_eof)return FALSE;
 if(ms_.buffer&&ms_.next_frame){keep=(DWORD)(ms_.bufend-ms_.next_frame);if(keep>IN_BYTES)keep=0;memmove(in_buf,ms_.next_frame,keep);}
 want=IN_BYTES-keep;pos=SetFilePointer(e_file,0,0,1);
 if(pos>=e_info.data_end)want=0;else if(want>e_info.data_end-pos)want=e_info.data_end-pos;
 if(want&&!ReadFile(e_file,in_buf+keep,want,&n,0))n=0;
 if(!n){e_eof=1;memset(in_buf+keep,0,MAD_BUFFER_GUARD);n=MAD_BUFFER_GUARD;}   /* lets libmad finish the last frame */
 mad_stream_buffer(&ms_,in_buf,keep+n);
 return TRUE;
}
/* One MP3 frame into the output. 0 = ok, 1 = end of the file, 2 = no sound output. */
static int e_decode_one(void){
 DWORD i,t0=GetTickCount(),dt,ms;
 for(;;){
  if(!ms_.buffer||ms_.error==MAD_ERROR_BUFLEN){ms_.error=MAD_ERROR_NONE;if(!e_refill())return 1;}
  if(!mad_frame_decode(&mf_,&ms_))break;
  if(ms_.error==MAD_ERROR_BUFLEN)continue;
  if(!MAD_RECOVERABLE(ms_.error))return 1;
  if(e_eof&&(DWORD)(ms_.bufend-ms_.next_frame)<=MAD_BUFFER_GUARD)return 1;
 }
 mad_synth_frame(&my_,&mf_);
 if(e_skip){e_skip--;return 0;}                                  /* after a jump the first frames miss their reservoir */
 if(!ao||my_.pcm.samplerate!=ao_rate){ao_submit();if(!ao_open(my_.pcm.samplerate))return 2;}
 for(i=0;i<my_.pcm.length;i++){
  short*o=ao_buf[ao_next]+2*ao_fill;
  o[0]=e_vol(e_scale(my_.pcm.samples[0][i]));o[1]=e_vol(e_scale(my_.pcm.samples[my_.pcm.channels>1?1:0][i]));
  if(++ao_fill==AO_FRAMES)ao_submit();                          /* blocks end on frame boundaries: the next one is checked before decoding */
 }
 e_done+=my_.pcm.length;e_frames_ok++;
 dt=GetTickCount()-t0;e_load_ms+=dt;if(dt>e_worst)e_worst=dt;
 ms=samples_ms(my_.pcm.length,my_.pcm.samplerate);e_audio_ms+=ms;
 return 0;
}
static void e_update_pos(void){                /* what is heard now: decoded minus what still waits in the queue */
 DWORD q=ao?ao_queued()*AO_FRAMES+ao_fill:0,d=e_done>q?e_done-q:0;
 e_pos_ms=e_base_ms+samples_ms(d,ao_rate?ao_rate:e_rate);
 if(e_len_ms&&e_pos_ms>e_len_ms)e_pos_ms=e_len_ms;
}
static void e_tell(DWORD what,DWORD seq){if(e_wnd)PostMessageW(e_wnd,WM_MUZ_TRACK,what,(LPARAM)seq);}

/* One pass of the engine: TRUE = it did work (call again soon), FALSE = nothing to do (wait). */
static DWORD e_seen;
__attribute__((noinline)) static BOOL e_step(void){
 DWORD seq=o_seq;
 if(seq!=e_seen){
  e_seen=seq;
  if(o_kind==1){ao_drop();if(e_open(o_path,o_pos))e_state=o_pause?E_PAUSE:E_PLAY;else{e_close_file();e_state=E_IDLE;e_tell(3,seq);}}
  else{ao_close();e_close_file();e_state=E_IDLE;}
  e_seq_done=seq;return TRUE;
 }
 if(e_state==E_IDLE)return FALSE;
 if(o_pause){if(ao&&!ao_paused){waveOutPause(ao);ao_paused=1;}e_state=E_PAUSE;e_update_pos();return FALSE;}
 if(ao&&ao_paused){waveOutRestart(ao);ao_paused=0;}
 e_state=E_PLAY;
 if(ao&&!ao_slot_free()){e_update_pos();return FALSE;}            /* the queue is full: ~1.2 s ahead */
 if(ao&&ao_queued()==0&&e_frames_ok>8)e_underruns++;
 switch(e_decode_one()){
  case 0:e_update_pos();return TRUE;
  case 2:e_close_file();e_state=E_IDLE;e_tell(3,seq);return TRUE;
 }
 /* end of this file: straight on with the next one, the queue keeps playing */
 ao_submit();
 if(n_ok){
  DWORD g=n_gen;WCHAR p[MAX_PATH];wncpy(p,n_path,MAX_PATH);
  if(n_ok&&g==n_gen){
   if(e_open(p,0)){e_tell(1,seq);return TRUE;}
   e_close_file();e_state=E_IDLE;e_tell(4,seq);return TRUE;
  }
 }
 e_close_file();e_state=E_IDLE;e_tell(2,seq);
 return TRUE;
}
static DWORD e_thread(void*arg){
 (void)arg;
 while(!o_quit){if(!e_step())Sleep(e_state==E_PLAY?8:30);}
 ao_close();e_close_file();return 0;
}
#endif
