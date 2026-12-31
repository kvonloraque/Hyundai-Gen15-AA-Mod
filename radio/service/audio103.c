/* Stage 3: Android Auto sound on the radio (car mode). Included into HyundaiDiag103.c after aa103.c.
 *
 * The radio has two wave devices (from its own programs): 0 = where Blue.exe plays Bluetooth music (stereo; heard
 * while Lisa's audio source is Bluetooth), 1 = where the navigation speaks (mono), laid over ANY source by the MICOM
 * after the navigation asked Lisa for the voice channel: LISA 0x8321 cmd 0x21 (request) / 0x22 (release) ->
 * CtrlAudio::SetAudioNaviChannelOn -> MICOM command 0x111 [1, on].
 * Mode A (default): AA music (channel 4, 48 kHz stereo) -> device 0, spoken guidance (5) and system sounds (6, both
 * 16 kHz mono) -> device 1 with the voice channel - the factory arrangement. Mode B: everything -> device 1.
 *
 * One waveOut stream per AA channel; the radio's wave driver mixes them. No threads: all of it runs in the session loop.
 * Speech is queued as it arrives behind a short silence, the cushion against a busy loop. Music has a longer way: while the map moves the
 * phone's data come up to 1.1 s late (report in issue #7: 29 gaps and 236 blocks thrown away in 14 minutes). It is held here first and
 * starts when 0.8 s of it are there; the driver gets only the next half second, so that the volume, the step back behind the voice and
 * another source are heard as soon as before. After a gap the late data fill the cushion at once, nothing of them is thrown away. */
#include <mmsystem.h>
#define AU_SLOTS 32
#define AU_SLOT_BYTES 16384UL
#define MU_MS 192UL                       /* bytes of music in one ms as the phone sends it: 48 kHz stereo; one message = 8 KiB = 43 ms */
#define MU_CUSHION 800UL                  /* ms held before the music starts */
#define MU_AHEAD 12UL                     /* pieces given to the driver: 0.5 s */
#define MU_FULL 30UL                      /* more than that waiting (1.3 s): behind the picture, so throw away down to the usual depth */
#define MU_USUAL 21UL
typedef struct {
 HWAVEOUT h;DWORD dev,irate,ichans,orate,ochans,next,last,bad_tick,phase;long prev;
 DWORD msgs,bytes,starts,dropped,werr,open_rc,queue_max;
 WAVEHDR hdr[AU_SLOTS];
} AU;
static AU au[3];static BYTE au_buf[3][AU_SLOTS][AU_SLOT_BYTES];
static DWORD au_mode,au_voice_on,au_voice_req,au_caps_done,au_trim;
static DWORD mu_len[AU_SLOTS],mu_held,mu_bytes,mu_on,mu_t,mu_late;      /* music held in au_buf[0] behind the pieces the driver has: slots next .. next+mu_held-1 */

/* ---- the radio's audio source and Android Auto's audio focus (stage 4) ----
 * Lisa publishes the current source as byte 0 of "StatusBarSharedMemory" (CtrlAudio::SetAudioSource ->
 * CMainWnd::UpdateStatusInfo): 0 FM, 1 AM, 2 CD, 3 USB, 4 iPod, 5 Bluetooth, 6 AUX; others (traffic info, mute) are
 * passing states. Read only. In mode A the music is audible only on 5: leaving it takes the focus away (the phone
 * pauses, as with a factory unit), coming back returns it. Armed only after 5 was really seen once. */
static const volatile BYTE*src_mem;static DWORD src_now=99,src_cand=99,src_tick,src_count,src_armed,foc_music,foc_taken,foc_t0,foc_losses,foc_hints;
static void src_open(void){
 HANDLE h;if(src_mem)return;
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,0,L"StatusBarSharedMemory");   /* size 0: only if Lisa made it */
 if(h){src_mem=(const volatile BYTE*)MapViewOfFile(h,FILE_MAP_READ,0,0,0);if(!src_mem)CloseHandle(h);}
 field(L"Radio audio source readable: ",src_mem!=NULL);
}
/* Music over Bluetooth: the launcher silences Bluetooth itself, the phone keeps its focus. */
static BOOL au_muted(void){return ctl->muted&&!sd_bt;}
static void foc_send(DWORD state){BYTE b[8];DWORD p=pf(b,0,1,state);p=pf(b,p,2,1);sess_send(0,0,0x0013,b,p);}   /* unsolicited */
static void au_focus(DWORD type){                       /* request from the phone, already granted (4 = release) */
 if(type==1){foc_music=1;foc_taken=0;foc_t0=GetTickCount();
  if(au_muted()){ctl->music_user=ctl->want_visible&&(DWORD)(foc_t0-aa_t0)>10000;ctl->music_n++;}}      /* silent now, so no sound follows: the launcher decides whether Android Auto takes over */
 else if(type==4){foc_music=0;foc_taken=0;}
}
static void src_poll(void){
 DWORD s,now=GetTickCount();
 if((DWORD)(now-src_tick)<100)return;
 src_tick=now;s=src_mem?src_mem[0]:99;
 if(s!=src_cand){src_cand=s;src_count=0;return;}
 if(src_count<3){src_count++;return;}
 if(s!=src_now){
  add(L"Radio audio source ");dec(src_now);add(L" -> ");dec(s);field(L" at ms ",now-aa_t0);src_now=s;
  if(s==5)src_armed=1;
 }
 /* the launcher's sound screen: another source was chosen = the same as the radio playing something else */
 if(au_muted()?foc_music&&!foc_taken&&(DWORD)(now-foc_t0)>600:!au_mode&&src_armed&&s<=6&&s!=5&&foc_music&&!foc_taken&&(DWORD)(now-foc_t0)>600){
  foc_send(3);foc_taken=1;foc_losses++;
  if((DWORD)(now-foc_t0)<2500&&(DWORD)(now-aa_t0)>10000&&ctl->want_visible){ctl->hint++;foc_hints++;}    /* the user just pressed play */
 }else if(!au_muted()&&(s==5||au_mode)&&foc_taken){foc_send(1);foc_taken=0;foc_t0=now;}
}

/* ---- microphone for the Assistant (channel 7) ----
 * As the radio's own service program records (Snowball.exe): wave input device 1, 16 kHz, 16 bit, mono - the format
 * announced to the phone. Open/close come from the phone; blocks of 32 ms are sent as they fill. */
#define MIC_SLOTS 16
#define MIC_BYTES 1024                    /* 32 ms; an outgoing message holds at most 2046 bytes */
static HWAVEIN mic_h;static WAVEHDR mic_hdr[MIC_SLOTS];static BYTE mic_buf[MIC_SLOTS][MIC_BYTES];
static DWORD mic_next,mic_sent,mic_acked,mic_opens,mic_rc,mic_dev,mic_peak,mic_drop;
static void mic_close(void){
 DWORD i;if(!mic_h)return;
 waveInStop(mic_h);waveInReset(mic_h);
 for(i=0;i<MIC_SLOTS;i++)if(mic_hdr[i].dwFlags)waveInUnprepareHeader(mic_h,&mic_hdr[i],sizeof(WAVEHDR));
 waveInClose(mic_h);mic_h=NULL;
 add(L"Microphone closed: blocks ");dec(mic_sent);add(L", acknowledged ");dec(mic_acked);add(L", dropped ");dec(mic_drop);field(L", loudest sample ",mic_peak);checkpoint();
}
static BOOL mic_open_dev(void){
 WAVEFORMATEX w;DWORD i,k,n;static const DWORD dev[2]={1,0};
 mic_close();
 w.wFormatTag=WAVE_FORMAT_PCM;w.nChannels=1;w.nSamplesPerSec=16000;w.wBitsPerSample=16;w.nBlockAlign=2;w.nAvgBytesPerSec=32000;w.cbSize=0;
 for(k=0;k<2;k++){mic_h=NULL;mic_dev=dev[k];mic_rc=waveInOpen(&mic_h,dev[k],&w,0,0,CALLBACK_NULL);if(!mic_rc&&mic_h)break;mic_h=NULL;}
 mic_opens++;mic_next=mic_sent=mic_acked=mic_peak=mic_drop=0;
 add(L"Microphone open: result ");dec(mic_rc);field(L", device ",mic_dev);
 if(!mic_h){checkpoint();return FALSE;}
 for(i=0;i<MIC_SLOTS;i++){
  for(n=0;n<sizeof(WAVEHDR);n++)((BYTE*)&mic_hdr[i])[n]=0;
  mic_hdr[i].lpData=(LPSTR)mic_buf[i];mic_hdr[i].dwBufferLength=MIC_BYTES;
  if(waveInPrepareHeader(mic_h,&mic_hdr[i],sizeof(WAVEHDR))||waveInAddBuffer(mic_h,&mic_hdr[i],sizeof(WAVEHDR)))mic_hdr[i].dwFlags=0;
 }
 waveInStart(mic_h);checkpoint();return TRUE;
}
static void mic_request(DWORD open){                     /* from the phone: 1 = listen, 0 = stop */
 BYTE o[8];DWORD p;BOOL ok=TRUE;
 if(open)ok=mic_open_dev();else mic_close();
 p=pf(o,0,1,0);p=pf(o,p,2,0);(void)ok;sess_send(7,0,0x8006,o,p);       /* accepted even without a device: silence, not a broken session */
}
static void mic_ack(void){mic_acked++;}
static void mic_tick(void){
 static BYTE m[8+MIC_BYTES];DWORD n,i,lo,hi;
 while(mic_h&&mic_hdr[mic_next].dwFlags&&(mic_hdr[mic_next].dwFlags&WHDR_DONE)){
  WAVEHDR*h=&mic_hdr[mic_next];n=h->dwBytesRecorded;if(n>MIC_BYTES)n=MIC_BYTES;n&=~1UL;
  if(n){
   for(i=0;i<n;i+=2){long s=*(short*)(mic_buf[mic_next]+i);DWORD a=(DWORD)(s<0?-s:s);if(a>mic_peak)mic_peak=a;}
   if(mic_sent-mic_acked<40){
    mul64(GetTickCount(),1000,&lo,&hi);
    for(i=0;i<4;i++){m[i]=(BYTE)(hi>>(24-8*i));m[4+i]=(BYTE)(lo>>(24-8*i));}
    mcopy(m+8,mic_buf[mic_next],n);if(sess_send(7,0,0x0000,m,8+n))mic_sent++;
   }else mic_drop++;
  }
  waveInUnprepareHeader(mic_h,h,sizeof(*h));
  for(i=0;i<sizeof(WAVEHDR);i++)((BYTE*)h)[i]=0;
  h->lpData=(LPSTR)mic_buf[mic_next];h->dwBufferLength=MIC_BYTES;
  if(waveInPrepareHeader(mic_h,h,sizeof(*h))||waveInAddBuffer(mic_h,h,sizeof(*h)))h->dwFlags=0;
  mic_next=(mic_next+1)%MIC_SLOTS;
 }
}

static void au_caps(void){
 UINT i,n=waveOutGetNumDevs();
 if(au_caps_done)return;au_caps_done=1;
 field(L"Wave output devices: ",n);
 for(i=0;i<n&&i<4;i++){WAVEOUTCAPS c;
  if(waveOutGetDevCaps(i,&c,sizeof(c))==0){add(L" device ");dec(i);add(L": ");add(c.szPname);hf(L" formats ",c.dwFormats);field(L"  channels ",c.wChannels);}}
 checkpoint();
}
static DWORD au_inflight(AU*a){
 DWORD i,n=0;for(i=0;i<AU_SLOTS;i++)if(a->hdr[i].dwFlags&&!(a->hdr[i].dwFlags&WHDR_DONE))n++;return n;
}
static void au_close(AU*a){
 DWORD i;
 if(a==&au[0])mu_held=mu_bytes=mu_on=0;
 if(!a->h)return;
 waveOutReset(a->h);
 for(i=0;i<AU_SLOTS;i++){if(a->hdr[i].dwFlags)waveOutUnprepareHeader(a->h,&a->hdr[i],sizeof(WAVEHDR));a->hdr[i].dwFlags=0;}
 waveOutClose(a->h);a->h=NULL;
}
/* The stream's own format first; the formats the radio's programs use as a fallback (converted below). */
static BOOL au_open(AU*a){
 DWORD f[4][2],i;WAVEFORMATEX w;
 f[0][0]=a->irate;f[0][1]=a->ichans;f[1][0]=44100;f[1][1]=a->ichans;f[2][0]=44100;f[2][1]=1;f[3][0]=22050;f[3][1]=1;
 for(i=0;i<4;i++){
  w.wFormatTag=WAVE_FORMAT_PCM;w.nChannels=(WORD)f[i][1];w.nSamplesPerSec=f[i][0];w.wBitsPerSample=16;
  w.nBlockAlign=(WORD)(2*f[i][1]);w.nAvgBytesPerSec=f[i][0]*w.nBlockAlign;w.cbSize=0;
  a->h=NULL;a->open_rc=waveOutOpen(&a->h,a->dev,&w,0,0,CALLBACK_NULL);
  if(!a->open_rc&&a->h){
   a->orate=f[i][0];a->ochans=f[i][1];a->next=a->phase=0;
   add(L"Sound: channel ");dec((DWORD)(a-au)+4);add(L" -> device ");dec(a->dev);add(L", ");dec(a->orate);field(L" Hz, channels ",a->ochans);checkpoint();
   return TRUE;
  }
  a->h=NULL;
 }
 a->bad_tick=GetTickCount();add(L"Sound: no format accepted, channel ");dec((DWORD)(a-au)+4);field(L", last error ",a->open_rc);checkpoint();
 return FALSE;
}
static void au_submit(AU*a,DWORD slot,DWORD bytes){
 WAVEHDR*h=&a->hdr[slot];DWORD i;
 if(h->dwFlags)waveOutUnprepareHeader(a->h,h,sizeof(*h));
 for(i=0;i<sizeof(*h);i++)((BYTE*)h)[i]=0;
 h->lpData=(LPSTR)au_buf[a-au][slot];h->dwBufferLength=bytes;
 if(waveOutPrepareHeader(a->h,h,sizeof(*h))||waveOutWrite(a->h,h,sizeof(*h))){a->werr++;h->dwFlags=0;return;}
 a->next=(slot+1)%AU_SLOTS;
}
static BOOL au_free(AU*a){DWORD f=a->hdr[a->next].dwFlags;return !f||(f&WHDR_DONE);}
static void au_silence(AU*a,DWORD ms){
 DWORD left=a->orate*ms/1000*2*a->ochans,k,i;
 while(left&&au_free(a)){k=left>AU_SLOT_BYTES?AU_SLOT_BYTES:left;for(i=0;i<k;i++)au_buf[a-au][a->next][i]=0;left-=k;au_submit(a,a->next,k);}
}
static void au_voice(DWORD on){
 HWND l;
 if(au_voice_on==on)return;
 l=FindWindowW(L"LISA",NULL);if(l)PostMessageW(l,0x8321,on?0x21:0x22,0);
 au_voice_on=on;if(on)au_voice_req++;
}
static short au_clip(long v){return (short)(v>32767?32767:v<-32768?-32768:v);}
/* PCM as the phone sent it -> the driver, in the format it took. num/den = gain. Music lies already in its slot and is changed in place: never more output than input there. */
static void au_put(DWORD k,const BYTE*p,DWORD n){
 AU*a=&au[k];DWORD now=GetTickCount(),frames,i,o,fi,num=1,den=1,step,avail,g=k?ctl->gain_voice:ctl->gain;short*out;const short*in=(const short*)p;
 /* music steps back while the phone speaks (device 1 is mixed by the MICOM: half is enough; mode B: a third) */
 if(k==0&&au[1].last&&(DWORD)(now-au[1].last)<900){den=au_mode?3:2;}
 if(g&&g!=101&&g<=201){num=g-1;den*=100;}else g=0;                /* volume from the sound screen; without it bit for bit as before */
 frames=n/(2*a->ichans);step=(((a->irate<<12)/a->orate)<<4)+((((a->irate<<12)%a->orate)<<4)/a->orate);   /* 16.16 input frames per output frame */
 if(a->irate==a->orate)step=0x10000UL;
 fi=a->phase;
 while((fi>>16)<frames){
  if(!au_free(a)){a->dropped++;a->phase=0;return;}                    /* queue full: the radio plays slower than the phone sends */
  out=(short*)au_buf[k][a->next];avail=AU_SLOT_BYTES/(2*a->ochans);
  for(o=0;o<avail&&(fi>>16)<frames;o++,fi+=step){
   i=fi>>16;
   if(a->ichans==2){long l=in[2*i],r=in[2*i+1];
    if(a->ochans==2){out[2*o]=au_clip(l*(long)num/(long)den);out[2*o+1]=au_clip(r*(long)num/(long)den);}
    else out[o]=au_clip((l+r)/2*(long)num/(long)den);}
   else{long s=in[i];if(step!=0x10000UL){long s0=i?in[i-1]:a->prev;s=s0+(((s-s0)*(long)((fi>>4)&0xfff))>>12);}   /* one sample late: no seam between messages */
    if(g)s=au_clip(s*(long)num/(long)den);
    if(a->ochans==2)out[2*o]=out[2*o+1]=(short)s;else out[o]=(short)s;}
  }
  au_submit(a,a->next,o*2*a->ochans);
 }
 a->phase=fi-(frames<<16);if(a->ichans==1)a->prev=in[frames-1];
}
/* Held music -> driver; every session loop and with every message. */
static void mu_feed(void){
 AU*a=&au[0];DWORD q,s;
 if(!a->h)return;
 if(ctl->muted)mu_held=mu_bytes=0;                                      /* another source was chosen: what the driver has is the end */
 q=au_inflight(a);if(!q)mu_on=0;
 if(!mu_held)return;
 if(!mu_on){                                                       /* the start, or nothing left to play: wait for the cushion, not longer than it lasts */
  if(mu_bytes<MU_CUSHION*MU_MS&&(DWORD)(GetTickCount()-mu_t)<MU_CUSHION)return;
  mu_on=1;a->starts++;a->phase=0;
  /* One slot of silence (85 ms) goes first: the driver plays from one buffer only, with a click every 25 ms, when the first write is shorter than two of them (CarPlay, test version). */
  s=(a->next+AU_SLOTS-1)%AU_SLOTS;a->next=s;for(q=0;q<AU_SLOT_BYTES;q++)au_buf[0][s][q]=0;
  mu_len[s]=AU_SLOT_BYTES;mu_held++;mu_bytes+=AU_SLOT_BYTES;q=0;
 }
 for(;mu_held&&q<MU_AHEAD;q++){s=a->next;mu_held--;mu_bytes-=mu_len[s];au_put(0,au_buf[0][s],mu_len[s]);a->next=(s+1)%AU_SLOTS;}
}
static void mu_hold(const BYTE*p,DWORD n){
 AU*a=&au[0];DWORD now=GetTickCount(),q=au_inflight(a),s,k;
 if(!q)mu_on=0;else if(mu_on&&(DWORD)(now-a->last)>mu_late)mu_late=now-a->last;
 if(!mu_on&&!mu_held)mu_t=now;
 a->last=now;q+=mu_held;if(q>a->queue_max)a->queue_max=q;
 if(q>=MU_FULL)au_trim=1;else if(q<=MU_USUAL)au_trim=0;
 if(au_trim){a->dropped++;return;}
 for(;n;n-=k,p+=k){
  s=(a->next+mu_held)%AU_SLOTS;k=n>AU_SLOT_BYTES?AU_SLOT_BYTES:n;
  if(mu_held>=AU_SLOTS-1||(a->hdr[s].dwFlags&&!(a->hdr[s].dwFlags&WHDR_DONE))){a->dropped++;return;}
  mcopy(au_buf[0][s],p,k);mu_len[s]=k;mu_held++;mu_bytes+=k;
 }
}
/* One message of PCM from the phone. */
static void au_play(DWORD k,const BYTE*p,DWORD n){
 AU*a=&au[k];DWORD now=GetTickCount(),q;
 if(!n)return;
 a->msgs++;a->bytes+=n;
 if(k==0&&ctl->muted){a->dropped++;return;}
 if(k==0){if(!ctl->music_t||now-ctl->music_t>1500){ctl->music_user=ctl->want_visible&&(DWORD)(now-aa_t0)>10000;ctl->music_n++;}ctl->music_t=now|1;}
 if(!a->h){if(a->bad_tick&&(DWORD)(now-a->bad_tick)<3000)return;if(!au_open(a))return;}
 if(a->dev==1)au_voice(1);
 if(k==0){mu_hold(p,n);mu_feed();return;}
 q=au_inflight(a);if(q>a->queue_max)a->queue_max=q;
 if(!q){a->starts++;a->prev=0;a->phase=0;au_silence(a,200);}        /* first data or after a gap: cushion (and channel switch) */
 a->last=now;au_put(k,p,n);
}
static void au_setup(void){
 static const DWORD rate[3]={48000,16000,16000},ch[3]={2,1,1};DWORD k;
 for(k=0;k<3;k++){au[k].irate=rate[k];au[k].ichans=ch[k];au[k].dev=k||au_mode?1:0;}
}
static void au_begin(void){
 DWORD i,k;for(k=0;k<3;k++)for(i=0;i<sizeof(AU);i++)((BYTE*)&au[k])[i]=0;
 au_voice_on=au_voice_req=0;au_mode=ctl->audio_mode?1:0;au_trim=mu_held=mu_bytes=mu_on=mu_late=0;au_setup();au_caps();field(L"Sound mode (0 = A, 1 = B): ",au_mode);
 src_open();src_now=src_cand=99;src_count=0;foc_music=foc_taken=foc_losses=foc_hints=0;mic_opens=0;
}
/* Every session loop: give the voice channel back ~1 s after the last spoken data; follow the menu's A/B switch. */
static void au_tick(void){
 DWORD k,now=GetTickCount(),busy=0;
 mic_tick();src_poll();mu_feed();
 if((ctl->audio_mode?1UL:0UL)!=au_mode){
  for(k=0;k<3;k++)au_close(&au[k]);
  au_voice(0);au_mode=ctl->audio_mode?1:0;au_setup();for(k=0;k<3;k++)au[k].bad_tick=0;
  field(L"Sound mode changed (0 = A, 1 = B): ",au_mode);return;}
 if(!au_voice_on)return;
 for(k=0;k<3;k++)if(au[k].dev==1&&au[k].h&&(au_inflight(&au[k])||(!k&&mu_held)||(DWORD)(now-au[k].last)<1000))busy=1;
 if(!busy)au_voice(0);
}
static void au_end(void){
 DWORD k;
 mic_close();field(L"Microphone opened: ",mic_opens);add(L"Music focus taken (radio on another source): ");dec(foc_losses);field(L", hints shown ",foc_hints);
 add(L"=== SOUND (channel: messages, bytes, starts after a gap, dropped, write errors, longest queue, last open result) ===\r\n");
 for(k=0;k<3;k++){AU*a=&au[k];add(L" ");dec(k+4);add(L": ");dec(a->msgs);add(L" ");dec(a->bytes);add(L" ");dec(a->starts);add(L" ");dec(a->dropped);add(L" ");
  dec(a->werr);add(L" ");dec(a->queue_max);add(L" ");dec(a->open_rc);nl();au_close(a);}
 field(L"Music: longest wait for data that nobody heard (ms): ",mu_late);field(L"Voice channel requested: ",au_voice_req);au_voice(0);checkpoint();
}
