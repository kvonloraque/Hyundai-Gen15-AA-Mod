/* USB103 launcher part: the encrypted Android Auto session after AUTH_COMPLETE,
 * capture of the phone's H.264 stream into phone_video.haa and the Play103 run.
 * Included into HyundaiDiag103.c after tls103.c (report helpers, capture unit,
 * stream/frame buffers and the HYTLS_* entry points come from there).
 *
 * Wire format (aasdk/openauto, f1xpl master): frame = channel, flags, 2-byte
 * size [, 4-byte plaintext total for FIRST], payload. Flags: FIRST 1, LAST 2,
 * BULK 3, CONTROL 4, ENCRYPTED 8. Encryption is per frame: every encrypted
 * frame payload is a whole number of TLS records, so each frame is fed and
 * read out on its own, in arrival order, whatever its channel. Messages are
 * joined per channel (FIRST..LAST). Message = 2-byte id + protobuf body.
 * Answers follow openauto: service discovery, channel open, sensors (driving
 * status 0, day or night as the launcher says), AV setup (status OK, max_unacked 1, config 0), video focus,
 * one ACK per media message, ping echo, audio focus GAIN/LOSS, nav focus 2. */
#define AA_CHANNELS 8
#define AA_FIRST 1
#define AA_LAST 2
#define AA_BULK 3
#define AA_CONTROL 4
#define AA_ENC 8
#define AA_SESSION_MS 240000UL   /* whole session (v4: time for prompts on the phone) */
#define AA_QUIET_MS 90000UL      /* nothing received at all (v4: was 25 s) */
#define AA_VIDEO_IDLE_MS 8000UL  /* no new frame after capture started */
#define AA_LIVE_MS 1800000UL     /* v7 live view: whole session up to 30 min */
#include "live103.h"
/* v7 live view (live_aa103.c, included at the end of this file) */
static DWORD live_geom,live_started,live_user_video,live_user_touch,live_fed,live_touch_sent;
static void live_au(const BYTE*,DWORD);static void live_config(const BYTE*,DWORD);static BOOL live_start(void);
static void live_pump(void);static BOOL live_player_gone(void);static DWORD live_waiting(void);
static DWORD pv64(BYTE*,DWORD,DWORD,DWORD);static void mul64(DWORD,DWORD,DWORD*,DWORD*);static void live_stop(void);static void live_reset(void);
#define HAA_MAX_AU 360
#define HAA_MAX_BYTES 3145728UL  /* Play103 reads at most 3 MiB */
#define HAA_MAX_RECORD 262144UL  /* Play103 per access unit limit */

static BYTE vid_msg[HAA_MAX_RECORD+16];        /* channel 3: id + timestamp + AU */
static BYTE ch_msg[AA_CHANNELS][16400];        /* other channels: whole messages; music is 8 KiB + 10 (was 4096: cut) */
static DWORD ch_len[AA_CHANNELS],ch_trunc[AA_CHANNELS];
static BYTE plainbuf[16384],txplain[2048];
static BYTE haa[HAA_MAX_BYTES];
static BYTE haa_cfg[1024];
static DWORD haa_len=20,haa_count,haa_idr,haa_full,haa_skipped,haa_cfg_len,haa_cfg_msgs,haa_cfg_big,haa_frames_seen,haa_empty;
static DWORD haa_level_orig=0xffffffffUL,haa_profile,haa_constraint,haa_patched,haa_sps,haa_max_au,haa_first_tick,haa_last_tick;
static BYTE haa_head[32];static DWORD haa_head_len;
static DWORD aa_rx_frames,aa_rx_msgs,aa_rx_bytes,aa_plain_frames,aa_dec_err,aa_dec_rc,aa_overflow,aa_desync,aa_bad_channel,aa_short;
static DWORD aa_tx_msgs,aa_tx_fail,aa_write_rc,aa_polls,aa_detached,aa_stop_reason,aa_session_ms;
static DWORD sd_req,sd_resp,open_req,open_mask,setup_mask,start_mask,stop_mask,focus_req,focus_sent,sensor_req,sensor_events,input_bind;
static DWORD night_asked,night_now,night_changes;       /* the phone wants to know about day and night, what it was told last */
static DWORD pings,audio_focus,audio_focus_last,nav_focus,voice_msgs,shutdown_req,acks,av_session[AA_CHANNELS],media_msgs[AA_CHANNELS];
static DWORD unk_count,unk_log[16][4],mic_open,rx_lost;
/* v13 timeline: a snapshot every 5 s (car test 2026-12-11: video ACKs stopped after ~70 s, cause unknown) */
#define TLN_MAX 400
static DWORD tln_n,tln_last,tln[TLN_MAX][20],vid_last_ms,vid_ack_ms;
static void tln_snap(void);
/* v10: head-unit pings once a second after service discovery (as aasdk/openauto); the phone answers 0x000c */
static DWORD ping_sent,ping_resp,ping_last,ping_last_resp_ms;
/* v7: last frames and reads before a decrypt error (radio v6, attempt 2: -0x7180 after 166 frames) */
static DWORD cache_mode,cache_info[16];
static void cache_query(DWORD mode){DWORD n=0,i;for(i=0;i<16;i++)cache_info[i]=0;
 if(!DeviceIoControl(capture.dev,CAP_CACHE,&mode,4,cache_info,sizeof(cache_info),&n,NULL))cache_info[1]=0xffffffffUL;}
static DWORD fr_log[16][4],fr_n,rd_log[16][4],rd_n,rx_bad,dec_ch,dec_fl,dec_len,dec_stream;static BYTE dec_head[48];
static char sd_name[64],sd_brand[64];
static DWORD play_present,play_started,play_wait,play_exit=0xffffffffUL,play_report,play_user,aa_verdict_code;
/* v4: message trace (time, direction, channel, id, length), the service discovery
 * request/response bytes and what every CAP_RECV returned. */
#define TR_MAX 64
static DWORD aa_t0,tr_n,tr[TR_MAX][5],tr_media;
static BYTE sd_rx[256],sd_tx[512];static DWORD sd_rx_len,sd_tx_len;
static DWORD rx_140,rx_167,rx_168,rx_other,rx_last_result,rx_last_state,rx_last_status,rx_last_tick;
static void tr_add(DWORD dir,DWORD ch,DWORD id,DWORD n){
 if((id==0x0000||id==0x0001||id==0x8004)&&ch>=3){if(++tr_media>6)return;}
 if(tr_n<TR_MAX){tr[tr_n][0]=GetTickCount()-aa_t0;tr[tr_n][1]=dir;tr[tr_n][2]=ch;tr[tr_n][3]=id;tr[tr_n][4]=n;}
 tr_n++;
}

static void mcopy(BYTE*d,const BYTE*s,DWORD n){memcpy(d,s,n);}
static DWORD sd_30,sd_bt,bye_ack,prio_high,prio_changes;   /* v26: pictures a second as announced (1 = 30), answer to our goodbye, thread priority */
static void put32(BYTE*p,DWORD v){p[0]=(BYTE)v;p[1]=(BYTE)(v>>8);p[2]=(BYTE)(v>>16);p[3]=(BYTE)(v>>24);}

/* ---- protobuf: varint and length-delimited fields only ---- */
static DWORD pv(BYTE*o,DWORD p,DWORD v){do{BYTE b=(BYTE)(v&0x7f);v>>=7;if(v)b|=0x80;o[p++]=b;}while(v);return p;}
static DWORD pf(BYTE*o,DWORD p,DWORD fieldno,DWORD v){p=pv(o,p,fieldno<<3);return pv(o,p,v);}
static DWORD pm(BYTE*o,DWORD p,DWORD fieldno,const BYTE*d,DWORD n){p=pv(o,p,(fieldno<<3)|2);p=pv(o,p,n);mcopy(o+p,d,n);return p+n;}
static DWORD ps(BYTE*o,DWORD p,DWORD fieldno,const char*s){DWORD n=0;while(s[n])n++;return pm(o,p,fieldno,(const BYTE*)s,n);}
static BOOL pb_varint(const BYTE*b,DWORD n,DWORD*i,DWORD*v){DWORD s=0;*v=0;
 while(*i<n){BYTE c=b[(*i)++];if(s<32)*v|=(DWORD)(c&0x7f)<<s;s+=7;if(!(c&0x80))return TRUE;if(s>63)return FALSE;}
 return FALSE;
}
/* First occurrence of a field: varint value, or pointer+length when delimited. */
static BOOL pb_get(const BYTE*b,DWORD n,DWORD want,DWORD*val,const BYTE**ptr,DWORD*len){
 DWORD i=0,key,v;
 while(i<n){
  if(!pb_varint(b,n,&i,&key))return FALSE;
  switch(key&7){
   case 0:if(!pb_varint(b,n,&i,&v))return FALSE;if((key>>3)==want&&val){*val=v;return TRUE;}break;
   case 1:i+=8;break;
   case 2:if(!pb_varint(b,n,&i,&v)||v>n-i)return FALSE;if((key>>3)==want&&ptr){*ptr=b+i;*len=v;return TRUE;}i+=v;break;
   case 5:i+=4;break;
   default:return FALSE;
  }
 }
 return FALSE;
}
static void pb_str(const BYTE*b,DWORD n,DWORD want,char*out,DWORD max){const BYTE*p=NULL;DWORD l=0,i;
 out[0]=0;if(!pb_get(b,n,want,NULL,&p,&l))return;
 for(i=0;i<l&&i+1<max;i++)out[i]=(char)(p[i]>=32&&p[i]<127?p[i]:'?');out[i]=0;
}
static void astr(const char*s){WCHAR c[2];c[1]=0;while(*s){c[0]=(WCHAR)(BYTE)*s++;add(c);}}

/* ---- transmit: one encrypted BULK frame per message ----
 * v6 (radio test v5: the OUT transfer carrying the 6th of 7 back-to-back
 * channel-open responses never completed, every later send failed).
 * Mode 1 (odd attempts): one frame per USB transfer as before, but while the
 * previous OUT is in flight the IN side keeps being read (no deadlock when the
 * phone writes before it reads again). Mode 2 (even attempts): frames are
 * queued and leave together, one USB transfer per batch, flushed after each
 * received batch. An OUT that cannot start for 3 s marks the send side stuck:
 * one driver snapshot goes into the report and the session ends (reason 13). */
static DWORD sess_poll(void);
static BYTE txq[4096];
static DWORD txq_len,tx_mode=1,tx_stuck,tx_stuck_state,tx_stuck_status,tx_stuck_seq,tx_batches,tx_wait_max,tx_polls;
static BOOL usb_out(const BYTE*p,DWORD len){
 IO_HEAD h;DWORD r,k,t0=GetTickCount(),w;
 if(tx_stuck)return FALSE;
 if(hl_mode){if(hl_tx(p,len))return TRUE;if(hl_detached){aa_detached=1;aa_stop_reason=5;}else{tx_stuck=1;aa_stop_reason=13;}return FALSE;}
 for(k=0;;k++){
  r=0;if(!DeviceIoControl(capture.dev,CAP_SEND,(void*)p,len,&h,sizeof(h),&r,NULL)||r<sizeof(h))return FALSE;
  if(h.result==140){w=GetTickCount()-t0;if(w>tx_wait_max)tx_wait_max=w;return TRUE;}
  if(h.result!=166)return FALSE;      /* 166: previous OUT still in flight */
  if((DWORD)(GetTickCount()-t0)>3000){
   tx_stuck=1;tx_stuck_state=h.state;tx_stuck_status=h.status;tx_stuck_seq=h.seq;
   fetch(CAP_INFO,L"SEND STUCK",FALSE);aa_stop_reason=13;return FALSE;
  }
  tx_polls++;if(sess_poll()==168){aa_detached=1;aa_stop_reason=5;return FALSE;}   /* keep reading meanwhile */
  Sleep(k<20?1:5);
 }
}
/* ---- v11 R1: every bulk OUT transfer a multiple of 4 bytes ----
 * Raw AOA tests AOA4..AOA7: an OUT transfer whose length is not a multiple of
 * 4 sometimes delivers a wrong first byte in its last, partial 32-bit word
 * (the byte 4 earlier); with lengths that are multiples of 4 no such error was
 * seen. One CAP_SEND = exactly one native bulk OUT transfer of that length
 * (driver acc_io/acc_submit), so the unit that must be aligned is the batch
 * handed to usb_out, not a single frame.
 * In batched mode messages are queued as plaintext. At flush the batch is cut
 * into AA frames as the protocol allows (FIRST/MIDDLE/LAST, each frame its own
 * TLS record, FIRST carries the 4-byte plaintext total) so that the transfer
 * length is a multiple of 4 and not of 512 (OUT is submitted without a ZLP, a
 * multiple of 512 would leave the phone's read open). An extra frame adds
 * 4 (header) + TLS overhead (AES-GCM: 29 = 1 mod 4), splitting a single-frame
 * message also adds the 4-byte total. Message content, order, encryption and
 * authentication are unchanged. If no message is long enough to split, one
 * head-unit ping is added to the batch. r1_mode 0 (control / experiment): the
 * same path without splitting. */
#define TXM_MAX 32
#define TXM_ROOM 3400UL                    /* plaintext + overhead before a forced flush */
static BYTE txm_buf[4096];
static DWORD txm_n,txm_used,txm_base,txm_ch[TXM_MAX],txm_fl[TXM_MAX],txm_off[TXM_MAX],txm_len[TXM_MAX];
static DWORD r1_mode=1,tls_ov=29,r1_ov_last,r1_ov_changes,r1_split_msgs,r1_extra_frames,r1_pings,r1_unaligned,r1_mod512,r1_aligned;
static DWORD r1_len_min=0xffffffffUL,r1_len_max,r1_nofit;
/* Length of the AA frame that will carry p bytes. Cable mode (AES-CBC, HMAC-SHA1): 4 + 5 + 16 + whole cipher blocks, always 1 mod 4, so any four frames
 * make a transfer that is a multiple of 4. With HMAC-SHA256 the length differs by 0 or 16, which changes nothing here. */
static DWORD fr_len(DWORD p){return car_cable?25+((p+36)&~15UL):4+tls_ov+p;}
static BOOL txm_add(DWORD ch,DWORD flags,const BYTE*plain,DWORD n){
 if(txm_n>=TXM_MAX||txm_used+n>sizeof(txm_buf))return FALSE;
 txm_ch[txm_n]=ch;txm_fl[txm_n]=flags;txm_off[txm_n]=txm_used;txm_len[txm_n]=n;mcopy(txm_buf+txm_used,plain,n);
 txm_used+=n;txm_base+=fr_len(n);txm_n++;return TRUE;
}
static void txm_ping(void){BYTE o[16];DWORD lo,hi,p;
 mul64(GetTickCount(),1000,&lo,&hi);o[0]=0x00;o[1]=0x0b;o[2]=0x08;p=pv64(o,3,lo,hi);
 if(txm_add(0,0,o,p)){r1_pings++;tr_add(1,0,0x000b,p-2);}
}
/* Extra frames k for the batch: 0 if already fine; -1 if none of 1..7 fits. */
static int txm_plan(DWORD*who){
 DWORD k,i,t,best=0,bl=0;
 for(i=0;i<txm_n;i++)if(txm_len[i]>bl){bl=txm_len[i];best=i;}
 *who=best;
 for(k=0;k<8;k++){
  t=txm_base;
  if(k){DWORD q;t+=4-fr_len(bl);for(q=0;q<=k;q++)t+=fr_len(bl/(k+1)+(q<bl%(k+1)?1:0));}
  if((t&3)||!(t&511)||t>4096)continue;
  if(k&&bl<k+1)continue;
  return (int)k;
 }
 return -1;
}
static BOOL tx_flush(void){
 DWORD i,q,parts,who=0,off,p,m,L=0,bits;int k=0,w;BOOL ok;
 if(!txm_n)return TRUE;
 if(r1_mode){
  k=txm_plan(&who);
  if(k<0||(k>0&&txm_len[who]<(DWORD)k+1)){txm_ping();k=txm_plan(&who);}
  if(k<0){k=0;r1_nofit++;}
 }
 for(i=0;i<txm_n;i++){
  parts=(i==who&&k>0)?(DWORD)k+1:1;off=txm_off[i];
  if(parts>1)r1_split_msgs++,r1_extra_frames+=parts-1;
  for(q=0;q<parts;q++){
   p=txm_len[i]/parts+(q<txm_len[i]%parts?1:0);
   w=tls_write(txm_buf+off,p);
   if(w!=(int)p){aa_write_rc=(DWORD)w;goto fail;}
   m=tls_drain(drainbuf,sizeof(drainbuf));
   if(!m||tls_drain(drainbuf+m,sizeof(drainbuf)-m))goto fail;
   if(!car_cable&&m-p!=tls_ov){tls_ov=m-p;r1_ov_last=tls_ov;r1_ov_changes++;}   /* next plan uses the measured overhead */
   bits=parts==1?AA_BULK:q==0?AA_FIRST:q==parts-1?AA_LAST:0;
   if(L+8+m>sizeof(txq))goto fail;
   txq[L]=(BYTE)txm_ch[i];txq[L+1]=(BYTE)(bits|AA_ENC|txm_fl[i]);txq[L+2]=(BYTE)(m>>8);txq[L+3]=(BYTE)m;L+=4;
   if(parts>1&&q==0){txq[L]=(BYTE)(txm_len[i]>>24);txq[L+1]=(BYTE)(txm_len[i]>>16);txq[L+2]=(BYTE)(txm_len[i]>>8);txq[L+3]=(BYTE)txm_len[i];L+=4;}
   mcopy(txq+L,drainbuf,m);L+=m;off+=p;
  }
  aa_tx_msgs++;
 }
 txm_n=txm_used=txm_base=0;
 if(L&3)r1_unaligned++;else r1_aligned++;
 if(!(L&511))r1_mod512++;
 if(L<r1_len_min)r1_len_min=L;
 if(L>r1_len_max)r1_len_max=L;
 txq_len=L;ok=usb_out(txq,L);tx_batches++;txq_len=0;if(!ok)aa_tx_fail++;return ok;
fail:
 txm_n=txm_used=txm_base=0;aa_tx_fail++;return FALSE;
}
static BOOL sess_send(DWORD ch,DWORD flags,DWORD id,const BYTE*body,DWORD n){
 DWORD m;int w;
 if(n+2>sizeof(txplain)){aa_tx_fail++;return FALSE;}
 txplain[0]=(BYTE)(id>>8);txplain[1]=(BYTE)id;mcopy(txplain+2,body,n);tr_add(1,ch,id,n);
 if(tx_mode==2){
  if((txm_n>=TXM_MAX-1||txm_base+fr_len(n+2)>TXM_ROOM||txm_used+n+2+16>sizeof(txm_buf))&&!tx_flush())return FALSE;
  if(!txm_add(ch,flags,txplain,n+2)){aa_tx_fail++;return FALSE;}
  return TRUE;
 }
 w=tls_write(txplain,n+2);
 if(w!=(int)(n+2)){aa_tx_fail++;aa_write_rc=(DWORD)w;return FALSE;}
 m=tls_drain(drainbuf,sizeof(drainbuf));
 if(!m||m+4>4096||tls_drain(drainbuf+m,sizeof(drainbuf)-m)){aa_tx_fail++;return FALSE;}
 frame[0]=(BYTE)ch;frame[1]=(BYTE)(AA_BULK|AA_ENC|flags);frame[2]=(BYTE)(m>>8);frame[3]=(BYTE)m;mcopy(frame+4,drainbuf,m);
 if(usb_out(frame,m+4)){aa_tx_msgs++;return TRUE;}
 aa_tx_fail++;return FALSE;
}
static BOOL send_status(DWORD ch,DWORD flags,DWORD id,DWORD fieldno,DWORD v){BYTE b[8];return sess_send(ch,flags,id,b,pf(b,0,fieldno,v));}

/* ---- capture: HAA = 'HAA1', 800, 480, 30, count; records: length, IDR flag, AU ---- */
/* SPS level 3.1 -> 3.0 (Stage27: OEM decoder freezes on 3.1). 1 = IDR slice. */
static DWORD haa_scan(BYTE*p,DWORD n){
 DWORD i,t;
 for(i=0;i+3<n;i++){
  if(p[i]||p[i+1]||p[i+2]!=1)continue;
  t=p[i+3]&0x1f;
  if(t==7&&i+6<n){haa_sps++;if(haa_level_orig==0xffffffffUL){haa_profile=p[i+4];haa_constraint=p[i+5];haa_level_orig=p[i+6];}
   if(p[i+6]==31){p[i+6]=30;haa_patched++;}}
  if(t==5)return 1;
  if(t==1)return 0;
  i+=3;
 }
 return 0;
}
static void haa_config(const BYTE*p,DWORD n){
 haa_cfg_msgs++;
 if(n>sizeof(haa_cfg)){haa_cfg_big++;return;}
 mcopy(haa_cfg,p,n);haa_cfg_len=n;
}
static void haa_au(const BYTE*p,DWORD n){
 DWORD total,rec,idr;
 haa_frames_seen++;
 if(haa_full)return;
 if(!n){haa_empty++;return;}
 total=haa_cfg_len+n;
 if(total>HAA_MAX_RECORD){haa_full=2;return;}
 if(haa_count>=HAA_MAX_AU||haa_len+8+total>HAA_MAX_BYTES){haa_full=1;return;}
 rec=haa_len+8;mcopy(haa+rec,haa_cfg,haa_cfg_len);mcopy(haa+rec+haa_cfg_len,p,n);
 idr=haa_scan(haa+rec,total);
 if(!haa_count&&!idr){haa_skipped++;return;}     /* decoder starts at an IDR */
 put32(haa+haa_len,total);put32(haa+haa_len+4,idr);
 if(!haa_count){haa_head_len=total<32?total:32;mcopy(haa_head,haa+rec,haa_head_len);haa_first_tick=GetTickCount();}
 haa_len=rec+total;haa_count++;haa_idr+=idr;haa_cfg_len=0;haa_last_tick=GetTickCount();
 if(total>haa_max_au)haa_max_au=total;
 if(haa_count>=HAA_MAX_AU)haa_full=1;
}

/* ---- message handlers ---- */
static void unknown(DWORD ch,DWORD id,DWORD fl,DWORD n){
 if(unk_count<16){unk_log[unk_count][0]=ch;unk_log[unk_count][1]=id;unk_log[unk_count][2]=fl;unk_log[unk_count][3]=n;}
 unk_count++;
}
static DWORD sd_audio(BYTE*o,DWORD p,DWORD ch,DWORD type,DWORD rate,DWORD chans){
 BYTE a[64],b[48],c[24];DWORD na,nb,nc;
 nc=pf(c,0,1,rate);nc=pf(c,nc,2,16);nc=pf(c,nc,3,chans);         /* AudioConfig */
 nb=pf(b,0,1,1);nb=pf(b,nb,2,type);nb=pm(b,nb,3,c,nc);            /* AVChannel AUDIO */
 na=pf(a,0,1,ch);na=pm(a,na,3,b,nb);                              /* ChannelDescriptor.av_channel */
 return pm(o,p,1,a,na);
}
static DWORD sd_build(BYTE*o){
 BYTE a[96],b[64],c[32];DWORD p=0,na,nb,nc;
 nc=pf(c,0,1,800);nc=pf(c,nc,2,480);                              /* TouchConfig */
 nb=pf(b,0,1,84);nb=pm(b,nb,2,c,nc);                              /* InputChannel: the only key, 84 = assistant (KEYCODE_SEARCH), touch_screen_config */
 na=pf(a,0,1,1);na=pm(a,na,4,b,nb);p=pm(o,p,1,a,na);
 nc=pf(c,0,1,13);nb=pm(b,0,1,c,nc);nc=pf(c,0,1,10);nb=pm(b,nb,1,c,nc);   /* DRIVING_STATUS, NIGHT_DATA */
 na=pf(a,0,1,2);na=pm(a,na,2,b,nb);p=pm(o,p,1,a,na);
 sd_30=ctl&&ctl->video_30;
 nc=pf(c,0,1,1);nc=pf(c,nc,2,sd_30?2:1);nc=pf(c,nc,3,0);nc=pf(c,nc,4,0);nc=pf(c,nc,5,140);   /* VideoConfig 480p, 1 = 60 / 2 = 30 fps (measured), dpi 140 */
 nb=pf(b,0,1,3);nb=pm(b,nb,4,c,nc);nb=pf(b,nb,5,1);               /* AVChannel VIDEO, available_while_in_call */
 na=pf(a,0,1,3);na=pm(a,na,3,b,nb);p=pm(o,p,1,a,na);
 /* Without the media channel the phone plays its music as if there were no car: over Bluetooth, when it is connected. Guidance stays here. */
 sd_bt=ctl&&ctl->music_bt;if(ctl)ctl->music_bt_on=sd_bt;
 if(!sd_bt)p=sd_audio(o,p,4,3,48000,2);
 p=sd_audio(o,p,5,1,16000,1);p=sd_audio(o,p,6,2,16000,1);
 /* v5: microphone (AV input, ChannelDescriptor field 5) on channel 7: AUDIO, 16000/16/1, available in call.
  * Radio test 2026-12-04: without it the phone answered the response with silence (no channel open). */
 nc=pf(c,0,1,16000);nc=pf(c,nc,2,16);nc=pf(c,nc,3,1);nb=pf(b,0,1,1);nb=pm(b,nb,2,c,nc);nb=pf(b,nb,3,1);
 na=pf(a,0,1,7);na=pm(a,na,5,b,nb);p=pm(o,p,1,a,na);
 p=ps(o,p,2,"Hyundai i40");p=ps(o,p,3,"i40");p=ps(o,p,4,"2013");p=ps(o,p,5,"0");p=pf(o,p,6,1);
 p=ps(o,p,7,"Hyundai");p=ps(o,p,8,"GEN15");p=ps(o,p,9,"103");p=ps(o,p,10,"1.03");p=pf(o,p,11,0);p=pf(o,p,12,0);p=ps(o,p,13,"Hyundai i40");   /* 13 display_name (newer protocol) */
 return p;
}
static void control_msg(DWORD id,const BYTE*b,DWORD n){
 BYTE o[512];DWORD v=0;
 if(id==0x0005){sd_rx_len=n<sizeof(sd_rx)?n:sizeof(sd_rx);mcopy(sd_rx,b,sd_rx_len);sd_req++;pb_str(b,n,4,sd_name,sizeof(sd_name));pb_str(b,n,5,sd_brand,sizeof(sd_brand));{DWORD k=sd_build(o);sd_tx_len=k<sizeof(sd_tx)?k:sizeof(sd_tx);mcopy(sd_tx,o,sd_tx_len);if(sess_send(0,0,0x0006,o,k))sd_resp++;}}
 else if(id==0x000b){pings++;sess_send(0,0,0x000c,b,n);}                 /* PingResponse echoes the timestamp */
 else if(id==0x000c){ping_resp++;ping_last_resp_ms=GetTickCount()-aa_t0;}
 else if(id==0x000d){nav_focus++;send_status(0,0,0x000e,1,2);}
 else if(id==0x000f){shutdown_req++;sess_send(0,0,0x0010,o,0);aa_stop_reason=6;}
 else if(id==0x0010){bye_ack=1;}
 else if(id==0x0011){voice_msgs++;}
 else if(id==0x0012){audio_focus++;pb_get(b,n,1,&v,NULL,NULL);audio_focus_last=v;send_status(0,0,0x0013,1,v==4?3:1);if(car_mode)au_focus(v);}
 else unknown(0,id,0,n);
}
static void sensor_event(DWORD type){
 BYTE o[16],c[8];DWORD nc;
 if(type==10){night_asked=1;night_now=ctl&&ctl->night?1:0;}
 nc=pf(c,0,1,type==10?night_now:0);
 if(type==13){if(sess_send(2,0,0x8003,o,pm(o,0,13,c,nc)))sensor_events++;}     /* driving status 0 */
 else if(type==10){if(sess_send(2,0,0x8003,o,pm(o,0,10,c,nc)))sensor_events++;} /* night */
}
/* mode 1 = projected (picture wanted), 2 = native (radio screen: the phone stops the video, the session stays) */
static void video_focus_send(DWORD mode,DWORD unsolicited){BYTE o[8];DWORD p=pf(o,0,1,mode);p=pf(o,p,2,unsolicited);if(sess_send(3,0,0x8008,o,p))focus_sent++;}
static void video_focus(void){video_focus_send(1,0);}
static void av_msg(DWORD ch,DWORD id,const BYTE*b,DWORD n,DWORD fl){
 BYTE o[16];DWORD p,v=0;
 /* v13: max_unacked 1 made the phone wait for each video ACK (relay round trip -> stalls); 4 in relay mode */
 if(id==0x8000){p=pf(o,0,1,2);p=pf(o,p,2,((hl_mode||car_cable)&&(ch==3||car_mode))?4:1);p=pf(o,p,3,0);if(sess_send(ch,0,0x8003,o,p))setup_mask|=1<<ch;if(ch==3){if(car_mode)car_focus_setup();else video_focus();}}
 else if(id==0x8001){if(pb_get(b,n,1,&v,NULL,NULL))av_session[ch]=v;start_mask|=1<<ch;}
 else if(id==0x8002){stop_mask|=1<<ch;if(ch==3&&haa_count&&!live_started&&!car_mode)aa_stop_reason=10;}
 else if(id==0x8007&&ch==3){focus_req++;if(car_mode){pb_get(b,n,2,&v,NULL,NULL);car_focus_request(v);}else video_focus();}
 else if(id==0x8005&&ch==7&&car_mode){pb_get(b,n,1,&v,NULL,NULL);if(v)mic_open++;mic_request(v);}
 else if(id==0x8004&&ch==7&&car_mode)mic_ack();
 else if(id==0x8005&&ch==7){mic_open++;p=pf(o,0,1,0);p=pf(o,p,2,0);sess_send(7,0,0x8006,o,p);}   /* AV input open: OK, no mic data */
 else if(id==0x0000||id==0x0001){
  media_msgs[ch]++;
  if(ch==3){
   if(ch_trunc[ch])haa_full=haa_full?haa_full:2;
   else if(id==0x0001){haa_config(b,n);live_config(b,n);if(car_mode)car_config(b,n);}
   else if(n>=8){tm_in(TM_VIDEO);live_au(b+8,n-8);haa_au(b+8,n-8);tm_out(TM_VIDEO);}
  }
  else if(car_mode&&id==0x0000&&ch>=4&&ch<=6&&n>8&&!ch_trunc[ch]){tm_in(TM_SOUND);au_play(ch-4,b+8,n-8);tm_out(TM_SOUND);}
  if(ch==3)vid_last_ms=GetTickCount()-aa_t0;
  p=pf(o,0,1,av_session[ch]);p=pf(o,p,2,1);if(sess_send(ch,0,0x8004,o,p)){acks++;if(ch==3)vid_ack_ms=GetTickCount()-aa_t0;}
 }
 else unknown(ch,id,fl,n);
}
static void aa_message(DWORD ch,DWORD fl){
 const BYTE*b=ch==3?vid_msg:ch_msg[ch];DWORD n=ch_len[ch],id,v=0;
 aa_rx_msgs++;
 if(n<2){aa_short++;return;}
 id=((DWORD)b[0]<<8)|b[1];b+=2;n-=2;tr_add(0,ch,id,n);
 if(ch&&id==0x0007){open_req++;pb_get(b,n,2,&v,NULL,NULL);if(send_status(ch,AA_CONTROL,0x0008,1,0))open_mask|=1<<ch;return;}
 if(ch==0)control_msg(id,b,n);
 else if(ch==1&&id==0x8002){input_bind++;send_status(1,0,0x8003,1,0);}
 else if(ch==2&&id==0x8001){sensor_req++;pb_get(b,n,1,&v,NULL,NULL);send_status(2,0,0x8002,1,0);sensor_event(v);}
 else if(ch>=3&&ch<=7)av_msg(ch,id,b,n,fl);
 else unknown(ch,id,fl,n);
}
static void aa_append(DWORD ch,const BYTE*p,DWORD n){
 BYTE*b;DWORD cap,k;
 if(ch>=AA_CHANNELS)return;
 b=ch==3?vid_msg:ch_msg[ch];cap=ch==3?sizeof(vid_msg):sizeof(ch_msg[0]);
 k=ch_len[ch]<cap?cap-ch_len[ch]:0;if(n>k){ch_trunc[ch]=1;n=k;}
 mcopy(b+ch_len[ch],p,n);ch_len[ch]+=n;
}
static void aa_frame(DWORD ch,DWORD fl,const BYTE*p,DWORD n,DWORD hole){
 DWORD t=fl&3,i,len;int r;
 aa_rx_frames++;
 {DWORD*f=fr_log[fr_n++%16];f[0]=ch;f[1]=fl;f[2]=n;f[3]=stream_len;}
 if(ch>=AA_CHANNELS)aa_bad_channel++;
 else if(t==AA_FIRST||t==AA_BULK){ch_len[ch]=0;ch_trunc[ch]=0;}
 if(fl&AA_ENC){
  /* every encrypted frame, any channel, in order: keeps the TLS sequence */
  if(car_cable){
   for(i=0;i<n;i+=len){
    len=n-i<5?0:5+(((DWORD)p[i+3]<<8)|p[i+4]);r=-1;
    if(len>5&&len<=n-i){tm_in(TM_TLS);r=tls_record(p+i,len,hole>=i&&hole<i+len?hole-i:0xffffffffUL,plainbuf,sizeof(plainbuf));tm_out(TM_TLS);}
    if(r<0){aa_dec_err++;aa_dec_rc=(DWORD)r;aa_stop_reason=8;dec_ch=ch;dec_fl=fl;dec_len=n;dec_stream=stream_len;mcopy(dec_head,p,n<48?n:48);return;}
    aa_append(ch,plainbuf,(DWORD)r);}
   if((t==AA_LAST||t==AA_BULK)&&ch<AA_CHANNELS)aa_message(ch,fl);
   return;}
  if(tls_feed(p,n)!=n){aa_dec_err++;aa_stop_reason=8;return;}
  for(;;){
   tm_in(TM_TLS);r=tls_read(plainbuf,sizeof(plainbuf));tm_out(TM_TLS);
   if(r>0){aa_append(ch,plainbuf,(DWORD)r);continue;}
   if(r!=TLS_WANT_READ){aa_dec_err++;aa_dec_rc=(DWORD)r;aa_stop_reason=8;
    dec_ch=ch;dec_fl=fl;dec_len=n;dec_stream=stream_len;mcopy(dec_head,p,n<48?n:48);return;}
   break;
  }
 }else{aa_plain_frames++;aa_append(ch,p,n);}
 if((t==AA_LAST||t==AA_BULK)&&ch<AA_CHANNELS)aa_message(ch,fl);
}
/* Bytes from one completed bulk IN transfer, appended to the frame stream. */
static DWORD sess_poll(void){
 IO_HEAD*h=(IO_HEAD*)rxbuf;DWORD r=0;
 aa_polls++;
 if(hl_mode){DWORD before=stream_len;r=hl_pump();
  if(r==140)rx_140++;else if(r==167)rx_167++;else if(r==168)rx_168++;else rx_other++;
  if(stream_len>before){aa_rx_bytes+=stream_len-before;rx_last_tick=GetTickCount()-aa_t0;return 140;}
  return r==140?167:r;}
 if(!DeviceIoControl(capture.dev,CAP_RECV,NULL,0,rxbuf,sizeof(rxbuf),&r,NULL)||r<sizeof(IO_HEAD)||h->magic!=0x41434331UL)return 0xffffffffUL;
 if(h->result==140)rx_140++;else if(h->result==167)rx_167++;else if(h->result==168)rx_168++;else rx_other++;
 if(h->result!=167){DWORD*d=rd_log[rd_n++%16];d[0]=h->result;d[1]=h->actual;d[2]=h->status;d[3]=r;}
 if((h->result==140||h->result==168)&&h->actual&&(h->status||r!=sizeof(IO_HEAD)+h->actual))rx_bad++;
 rx_last_result=h->result;rx_last_state=h->state;rx_last_status=h->status;if(h->result!=167)rx_last_tick=GetTickCount()-aa_t0;
 if((h->result==140||h->result==168)&&!h->status&&h->actual&&r==sizeof(IO_HEAD)+h->actual){
  if(stream_len+h->actual<=sizeof(stream)){mcopy(stream+stream_len,rxbuf+sizeof(IO_HEAD),h->actual);stream_len+=h->actual;aa_rx_bytes+=h->actual;hole_note(h->actual);}
  else aa_overflow++;
 }
 return h->result;
}
static void sess_parse(void){
 DWORD off=0,fl,hdr,size;
 while(stream_len-off>=4&&!aa_stop_reason){
  fl=stream[off+1];hdr=((fl&3)==AA_FIRST)?8:4;size=((DWORD)stream[off+2]<<8)|stream[off+3];
  if(hdr+size>sizeof(stream)-16384){aa_desync=1;aa_stop_reason=9;break;}
  if(stream_len-off<hdr+size)break;
  {DWORD hole=car_cable?hole_in(off+hdr,off+hdr+size):0xffffffffUL;aa_frame(stream[off],fl,stream+off+hdr,size,hole==0xffffffffUL?hole:hole-off-hdr);}
  off+=hdr+size;
 }
 if(off){if(off<stream_len)memmove(stream,stream+off,stream_len-off);stream_len-=off;hole_shift(off);}
}

/* ---- HAA file, Play103 and its report ---- */
static BOOL haa_save(void){
 WCHAR p[MAX_PATH];HANDLE f;DWORD done=0,n,w;BOOL ok=TRUE;
 put32(haa,0x31414148UL);put32(haa+4,800);put32(haa+8,480);put32(haa+12,30);put32(haa+16,haa_count);
 sibling(p,L"phone_video.haa");
 f=CreateFileW(p,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE){field(L"HAA create error: ",GetLastError());return FALSE;}
 while(ok&&done<haa_len){n=haa_len-done;if(n>65536)n=65536;w=0;ok=WriteFile(f,haa+done,n,&w,NULL)&&w==n;done+=w;}
 if(!FlushFileBuffers(f))ok=FALSE;
 CloseHandle(f);field(L"HAA bytes written: ",done);return ok&&done==haa_len;
}
static void merge_player_report(void){
 WCHAR p[MAX_PATH];HANDLE f;DWORD n,total=0,w;BYTE*b=plainbuf;BOOL first=TRUE;
 sibling(p,L"HyundaiPlay103-report.txt");
 f=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 if(f==INVALID_HANDLE_VALUE){field(L"Player report open error: ",GetLastError());checkpoint();return;}
 add(L"--- PLAYER REPORT (HyundaiPlay103-report.txt) ---\r\n");checkpoint();
 while(total<262144){
  n=0;if(!ReadFile(f,b,4096,&n,NULL)||!n||(n&1))break;
  if(first&&b[0]==0xff&&b[1]==0xfe){b+=2;n-=2;}
  if(n&&logok&&(!WriteFile(logh,b,n,&w,NULL)||w!=n))logok=FALSE;
  b=plainbuf;first=FALSE;total+=n;
 }
 CloseHandle(f);play_report=total;
 add(L"\r\n--- END PLAYER REPORT ---\r\n");field(L"Player report bytes merged: ",total);checkpoint();
}
static void play_capture(void){
 WCHAR exe[MAX_PATH],rep[MAX_PATH];PROCESS_INFORMATION pi;DWORD rc;
 add(L"\r\n=== PLAY103 ===\r\n");
 sibling(exe,L"HyundaiPlay103.exe");sibling(rep,L"HyundaiPlay103-report.txt");
 play_present=GetFileAttributesW(exe)!=0xffffffffUL;field(L"Player present: ",play_present);checkpoint();
 if(!play_present)return;
 DeleteFileW(rep);
 pi.hProcess=pi.hThread=NULL;
 play_started=CreateProcessW(exe,NULL,NULL,NULL,FALSE,0,NULL,NULL,NULL,&pi);
 field(L"Player started: ",play_started);if(!play_started){field(L"Player start error: ",GetLastError());checkpoint();return;}
 checkpoint();
 rc=WaitForSingleObject(pi.hProcess,haa_count*1000/30+60000);play_wait=rc;field(L"Player wait result: ",rc);
 if(rc){field(L"Player terminated after timeout: ",TerminateProcess(pi.hProcess,22));}
 if(!GetExitCodeProcess(pi.hProcess,&play_exit))play_exit=0xffffffffUL;hf(L"Player exit code: ",play_exit);
 CloseHandle(pi.hThread);CloseHandle(pi.hProcess);checkpoint();
 merge_player_report();
 play_user=(DWORD)MessageBoxW(NULL,L"Czy byl widoczny obraz z telefonu (Android Auto)?",L"Diag103 - pytanie",MB_YESNO);
 field(L"User saw phone video (6=yes,7=no): ",play_user);checkpoint();
}
static void tln_snap(void){
 DWORD*e;
 e=tln[tln_n%TLN_MAX];tln_n++;       /* ring: keeps the newest TLN_MAX snapshots (was: stopped after ~33 min) */
 e[0]=GetTickCount()-aa_t0;e[1]=hl_tx_frames;e[2]=hl_rx_frames;e[3]=hl_retx;e[4]=hl_crc_err;e[5]=hl_ooo;e[6]=hl_full;
 e[7]=media_msgs[3];e[8]=media_msgs[4]+media_msgs[5]+media_msgs[6];e[9]=acks;e[10]=live_touch_sent;e[11]=aa_rx_bytes;e[12]=hl_send_err;e[13]=hl_busy;
 e[14]=tm_ms[TM_RECV];e[15]=tm_ms[TM_SEND];e[16]=tm_ms[TM_TLS];e[17]=tm_ms[TM_SLEEP];e[18]=live_waiting();e[19]=prio_high;
}
static void aa_session(void){
 DWORD t0=GetTickCount(),now,r,last_rx,i,saved=0,work_t=t0,miss=0;aa_t0=t0;bye_ack=0;tm_reset();
 add(L"\r\n=== AA SESSION ===\r\n");checkpoint();
 last_rx=t0;
 /* v7 variants: send mode 2,1,1,2,... (batched / frame per transfer), picture: bar+800x432, full 800x480, ... */
 /* v10 variants (bit0 cache maintenance, bit1 transfer pool, bit2 page-aligned 4 KiB buffers), batched, bar:
  * 1: cache+page, 2: page only, 3: cache+pool+page, 4: cache only (= v8, control) */
 /* v11 variants, all batched, cache maintenance + page buffers (5) as baseline:
  * 1: R1 aligned OUT lengths, 2: experiment, OUT buffer shifted so that its END is word aligned (bit3), no R1,
  * 3: R1 again, 4: control, neither. Judge OUT by the phone's logcat (BAD_DECRYPT = an OUT record failed). */
 {static const DWORD modes[4]={5,13,5,5},r1[4]={1,0,1,0};cache_mode=modes[(round_no-1)%4];r1_mode=r1[(round_no-1)%4];}
 /* v12 relay mode: HLNK frames are aligned by themselves (R1 and the end-alignment experiment not needed) */
 if(hl_mode){cache_mode=5|16;r1_mode=0;}
 if(car_cable){cache_mode=5;r1_mode=1;}
 /* v18: relay mode full screen 800x480 1:1, no bar (exit: phone unplugged, or hold the top-left corner 5 s) */
 tx_mode=2;live_geom=hl_mode||car_cable?1:0;
 cache_query(cache_mode);field(L"USB buffer mode (bit0 cache, bit1 transfer pool, bit2 page buffers, bit3 OUT end aligned): ",cache_mode);field(L" CacheRangeFlush available: ",cache_info[0]);
 field(L"R1 aligned OUT transfers (1=on): ",r1_mode);
 if(car_mode)car_session_begin();else live_start();
 sess_parse();tx_flush();
 while(!aa_stop_reason){
  now=GetTickCount();
  if(haa_full&&!live_started&&!car_mode){aa_stop_reason=haa_full==1?1:2;break;}
  if(!car_mode&&(DWORD)(now-t0)>(live_started?AA_LIVE_MS:AA_SESSION_MS)){aa_stop_reason=4;break;}
  if(!live_started&&!car_mode&&haa_count&&(DWORD)(now-haa_last_tick)>AA_VIDEO_IDLE_MS){aa_stop_reason=3;break;}
  if(car_mode?(DWORD)(now-last_rx)>15000:!live_started&&(DWORD)(now-last_rx)>AA_QUIET_MS){aa_stop_reason=11;break;}
  if(car_mode){car_tick();if(aa_stop_reason)break;}else if(live_player_gone()){aa_stop_reason=14;break;}
  if(sd_resp&&(DWORD)(now-ping_last)>=1000){BYTE o[16];DWORD lo,hi,p;ping_last=now;mul64(now,1000,&lo,&hi);
   o[0]=0x08;p=pv64(o,1,lo,hi);if(sess_send(0,0,0x000b,o,p))ping_sent++;}
  if((DWORD)(now-tln_last)>=5000){tln_last=now;tln_snap();}
  live_pump();tx_flush();
  r=sess_poll();
  if(r==0xffffffffUL){aa_stop_reason=7;break;}
  if(r==168){aa_detached=1;aa_stop_reason=5;}
  /* v5: 161 = accessory no longer bound/registered (radio test, attempt 1): one driver snapshot, stop after 100 */
  if(r==161){if(!rx_lost++)fetch(CAP_INFO,L"RECEIVE LOST (161)",FALSE);if(rx_lost>=100){aa_stop_reason=12;break;}}
  /* v26: above the player's priority (car_tick) a busy stretch must end: the other programs get their turn every 15 ms */
  if(r==140){last_rx=GetTickCount();miss=0;sess_parse();tx_flush();
   if((DWORD)(GetTickCount()-work_t)>=15){tm_in(TM_SLEEP);Sleep(1);tm_out(TM_SLEEP);work_t=GetTickCount();}else Sleep(0);}
  else{tm_in(TM_SLEEP);Sleep((DWORD)(now-last_rx)>5000?(live_started||car_mode?10:50):(DWORD)(now-last_rx)>1000?10:++miss<=4?1:2);tm_out(TM_SLEEP);work_t=GetTickCount();}
 }
 /* v26: ended by us: say goodbye as a factory unit does (an abruptly closed session can hang the phone's server) */
 if(aa_stop_reason==15||aa_stop_reason==16){
  BYTE o[4];DWORD why=aa_stop_reason,w0=GetTickCount();
  if(sess_send(0,0,0x000f,o,pf(o,0,1,1))){tx_flush();
   while(!bye_ack&&(DWORD)(GetTickCount()-w0)<500){aa_stop_reason=0;r=sess_poll();if(r==140)sess_parse();else if(r!=167)break;else Sleep(2);tx_flush();}}
  aa_stop_reason=why;field(L"Goodbye answered by the phone: ",bye_ack);
 }
 if(aa_stop_reason==5)sess_parse();
 tx_flush();
 tln_snap();
 aa_session_ms=GetTickCount()-t0;
 field(L"Session stop reason: ",aa_stop_reason);
 add(L"(1=capture full 2=access unit too large 3=video idle 4=session time 5=detached 6=shutdown 7=receive error 8=decrypt error 9=frame desync 10=video stop 11=phone quiet 12=accessory lost 13=send stuck 14=live player closed 15=ended from the menu 16=picture setting changed)\r\n");
 field(L"Pictures a second asked for: ",sd_30?30:60);field(L"Music over Bluetooth (no media channel): ",sd_bt);field(L"Priority changes: ",prio_changes);tm_report();
 field(L"Session ms: ",aa_session_ms);field(L"Receive polls: ",aa_polls);field(L"Bytes received: ",aa_rx_bytes);
 field(L"Frames: ",aa_rx_frames);field(L"Messages: ",aa_rx_msgs);field(L"Plain frames: ",aa_plain_frames);
 field(L"Decrypt errors: ",aa_dec_err);hf(L"Last decrypt result: ",aa_dec_rc);field(L"Stream overflow: ",aa_overflow);field(L"Frame desync: ",aa_desync);
 field(L"Bad channel frames: ",aa_bad_channel);field(L"Short messages: ",aa_short);
 field(L"Send mode (1=frame per transfer, 2=batched): ",tx_mode);field(L"Send batches: ",tx_batches);field(L"Longest wait for OUT (ms): ",tx_wait_max);
 field(L"R1: transfers multiple of 4: ",r1_aligned);field(L"R1: transfers NOT multiple of 4: ",r1_unaligned);field(L"R1: transfers multiple of 512: ",r1_mod512);
 field(L"R1: messages split: ",r1_split_msgs);field(L"R1: extra frames: ",r1_extra_frames);field(L"R1: padding pings: ",r1_pings);field(L"R1: batches without a fitting split: ",r1_nofit);
 field(L"R1: TLS record overhead (bytes): ",tls_ov);field(L"R1: overhead changes: ",r1_ov_changes);field(L"R1: shortest transfer: ",r1_len_min==0xffffffffUL?0:r1_len_min);field(L"R1: longest transfer: ",r1_len_max);
 field(L"Reads while waiting for OUT: ",tx_polls);field(L"Send stuck: ",tx_stuck);
 if(tx_stuck){field(L" stuck OUT state: ",tx_stuck_state);hf(L" stuck OUT status: ",tx_stuck_status);field(L" stuck OUT seq: ",tx_stuck_seq);}
 field(L"Messages sent: ",aa_tx_msgs);field(L"Send failures: ",aa_tx_fail);hf(L"Last write result: ",aa_write_rc);
 field(L"Bad reads (status or size): ",rx_bad);
 cache_query(0xffffffffUL);
 field(L"Cache: CacheRangeFlush available: ",cache_info[0]);field(L"Cache: mode (bit0 cache, bit1 pool): ",cache_info[1]);field(L"Cache: IN reads checked: ",cache_info[2]);
 field(L"Cache: STALE (data changed after invalidate): ",cache_info[3]);field(L"Cache: LATE (changed after completion): ",cache_info[4]);
 field(L"Cache: flushes: ",cache_info[5]);field(L"Cache: last stale length: ",cache_info[6]);
 hf(L"Buffer: old IN buffer address: ",cache_info[7]);field(L" page offset: ",cache_info[7]&4095);
 hf(L"Buffer: old OUT buffer address: ",cache_info[8]);field(L" page offset: ",cache_info[8]&4095);
 hf(L"Buffer: page IN buffer address: ",cache_info[9]);
 field(L"Buffer: IN reads crossing a 4 KiB page: ",cache_info[10]);field(L"Buffer: OUT sends crossing a 4 KiB page: ",cache_info[11]);
 field(L"Buffer: OUT sends with end-aligned (shifted) start: ",cache_info[12]);field(L"Buffer: OUT sends not shifted (no room): ",cache_info[13]);
 field(L"USB tasks created: ",cache_info[14]);field(L"USB tasks freed (v19; must follow created): ",cache_info[15]);
 if(hl_mode)hl_report();
 if(car_cable){add(L"=== CABLE MODE (no phone app, AES-CBC) ===\r\n");field(L"Records from the phone: ",tls_mended(0));field(L"Lost bytes found again: ",tls_mended(1));field(L"Complete checks for them: ",tls_mended(2));
  field(L"Records refused: ",tls_mended(3));field(L"Transfers with a length not a multiple of 4, not looked at: ",hole_lost);checkpoint();}
 field(L"Last video message at ms: ",vid_last_ms);field(L"Last video ACK sent at ms: ",vid_ack_ms);
 add(L"--- TIMELINE every 5 s (ms, link tx, rx, retransmits, CRC errors, out of order, stream full, video msgs, audio msgs, ACKs sent, touches, bytes received, send errors, OUT busy, then ms in receive / send / decrypt / sleep, picture bytes waiting, priority) ---\r\n");
 if(tln_n>TLN_MAX)field(L"Timeline: oldest snapshots overwritten: ",tln_n-TLN_MAX);
 for(i=tln_n>TLN_MAX?tln_n-TLN_MAX:0;i<tln_n;i++){DWORD k,*e=tln[i%TLN_MAX];for(k=0;k<20;k++){if(k)add(L" ");dec(e[k]);}nl();}
 checkpoint();
 add(L"--- LAST 16 FRAMES (channel, flags, size, stream bytes before) ---\r\n");
 for(i=fr_n>16?fr_n-16:0;i<fr_n;i++){DWORD*f=fr_log[i%16];dec(f[0]);hf(L" ",f[1]);dec(f[2]);add(L" ");dec(f[3]);nl();}
 add(L"--- LAST 16 READS (result, actual, status, bytes returned) ---\r\n");
 for(i=rd_n>16?rd_n-16:0;i<rd_n;i++){DWORD*d=rd_log[i%16];dec(d[0]);add(L" ");dec(d[1]);hf(L" ",d[2]);dec(d[3]);nl();}
 if(aa_dec_err){field(L"Decrypt failed on channel ",dec_ch);hf(L" flags ",dec_fl);field(L" size ",dec_len);field(L" stream bytes ",dec_stream);byteshex(L" frame head: ",dec_head,dec_len<48?dec_len:48);}
 checkpoint();
 field(L"Service discovery requests: ",sd_req);field(L"Service discovery responses: ",sd_resp);
 add(L"Phone device name: ");astr(sd_name);nl();add(L"Phone brand: ");astr(sd_brand);nl();
 field(L"Channel open requests: ",open_req);hf(L"Channels opened (bit mask): ",open_mask);
 hf(L"AV setup answered (mask): ",setup_mask);hf(L"AV started (mask): ",start_mask);hf(L"AV stopped (mask): ",stop_mask);
 field(L"Video session: ",av_session[3]);field(L"Video focus requests: ",focus_req);field(L"Video focus indications: ",focus_sent);
 field(L"Sensor start requests: ",sensor_req);field(L"Sensor events sent: ",sensor_events);add(L"Night told to the phone (1 = dark map): ");dec(night_now);field(L", changes on the way: ",night_changes);field(L"Input binding requests: ",input_bind);
 field(L"Pings: ",pings);field(L"Head-unit pings sent: ",ping_sent);field(L"Ping answers from phone: ",ping_resp);field(L"Last ping answer at ms: ",ping_last_resp_ms);field(L"Audio focus requests: ",audio_focus);field(L"Last audio focus type: ",audio_focus_last);
 field(L"Navigation focus requests: ",nav_focus);field(L"Voice session messages: ",voice_msgs);field(L"Shutdown requests: ",shutdown_req);
 for(i=1;i<AA_CHANNELS;i++)if(media_msgs[i]){field(L"Media messages, channel ",i);field(L" count: ",media_msgs[i]);}
 field(L"Microphone open requests: ",mic_open);field(L"Media ACKs sent: ",acks);field(L"Unknown messages: ",unk_count);
 field(L"CAP_RECV data (140): ",rx_140);field(L"CAP_RECV pending (167): ",rx_167);field(L"CAP_RECV detached (168): ",rx_168);field(L"CAP_RECV other: ",rx_other);
 field(L"CAP_RECV last result: ",rx_last_result);field(L"CAP_RECV last IN state: ",rx_last_state);hf(L"CAP_RECV last IN status: ",rx_last_status);field(L"Last non-pending CAP_RECV at ms: ",rx_last_tick);
 add(L"--- MESSAGE TRACE (ms, RX/TX, channel, id, length) ---\r\n");
 for(i=0;i<tr_n&&i<TR_MAX;i++){dec(tr[i][0]);add(tr[i][1]?L" TX ch ":L" RX ch ");dec(tr[i][2]);hf(L" id ",tr[i][3]);field(L" len ",tr[i][4]);}
 field(L"Trace entries (incl. not listed): ",tr_n);checkpoint();
 hexdump(L"Service discovery request ",sd_rx,sd_rx_len);hexdump(L"Service discovery response ",sd_tx,sd_tx_len);checkpoint();
 for(i=0;i<unk_count&&i<16;i++){field(L" channel ",unk_log[i][0]);hf(L" id ",unk_log[i][1]);hf(L" flags ",unk_log[i][2]);field(L" length ",unk_log[i][3]);}
 checkpoint();
 add(L"\r\n=== VIDEO CAPTURE ===\r\n");
 field(L"Video frames seen: ",haa_frames_seen);field(L"Codec config messages: ",haa_cfg_msgs);field(L"Codec config too large: ",haa_cfg_big);
 field(L"Skipped before first IDR: ",haa_skipped);field(L"Empty frames: ",haa_empty);
 field(L"Access units saved: ",haa_count);field(L"IDR access units: ",haa_idr);field(L"HAA bytes: ",haa_len);field(L"Largest access unit: ",haa_max_au);
 field(L"Capture limit reached (1=count/size 2=too large): ",haa_full);field(L"Capture ms: ",haa_count?haa_last_tick-haa_first_tick:0);
 field(L"SPS seen: ",haa_sps);field(L"SPS profile_idc: ",haa_profile);hf(L"SPS constraint flags: ",haa_constraint);
 field(L"SPS level_idc original: ",haa_level_orig==0xffffffffUL?0:haa_level_orig);field(L"SPS level 31 -> 30 patched: ",haa_patched);
 if(haa_head_len)byteshex(L"First access unit head: ",haa_head,haa_head_len);
 checkpoint();
 if(haa_count&&!car_mode){saved=haa_save();field(L"phone_video.haa saved: ",saved);checkpoint();}
 if(car_mode){car_session_end();aa_verdict_code=live_fed?7:(start_mask&8)||media_msgs[3]?4:open_mask?3:sd_resp?2:1;}
 else if(live_started){
  live_stop();
  /* 7/8 only when the player really fed frames / touches really went to the phone */
  aa_verdict_code=live_user_video==6&&live_fed?(live_user_touch==6&&live_touch_sent?8:7):saved?5:(start_mask&8)||media_msgs[3]?4:open_mask?3:sd_resp?2:1;
 }else{
  if(saved)play_capture();
  aa_verdict_code=saved&&play_user==6?6:saved?5:(start_mask&8)||media_msgs[3]?4:open_mask?3:sd_resp?2:1;
 }
}

/* USB103 v3: next attempt in the same process (driver stays loaded). Every
 * per-attempt variable of tls103.c and this file back to its start value;
 * the big buffers need no clearing (their lengths are reset). */
static void session_reset(void){
 DWORD i;
 hole_n=hole_lost=0;stream_len=msg_len=msg_total=msg_flags=msg_partial=tls_cap_len=0;
 tls_dll=tls_selftest=tls_creds=tls_open=tls_first_step=tls_hello=tls_steps=tls_last_step=tls_done=0;
 tls_auth_sent=tls_peer_flags=tls_last_error=tls_rx_frames=tls_rx_msgs=tls_rx_tls_msgs=tls_rx_other=0;
 tls_tx_msgs=tls_rx_bytes=tls_polls=tls_detached=tls_fail=tls_after_auth_id=tls_after_auth_flags=tls_after_auth_len=0;
 tls_send_fail=tls_close=tls_verdict_code=0;
 for(i=0;i<AA_CHANNELS;i++){ch_len[i]=ch_trunc[i]=av_session[i]=media_msgs[i]=0;}
 haa_len=20;haa_count=haa_idr=haa_full=haa_skipped=haa_cfg_len=haa_cfg_msgs=haa_cfg_big=haa_frames_seen=haa_empty=0;
 haa_level_orig=0xffffffffUL;haa_profile=haa_constraint=haa_patched=haa_sps=haa_max_au=haa_first_tick=haa_last_tick=0;
 haa_head_len=0;
 aa_rx_frames=aa_rx_msgs=aa_rx_bytes=aa_plain_frames=aa_dec_err=aa_dec_rc=aa_overflow=aa_desync=aa_bad_channel=aa_short=0;
 aa_tx_msgs=aa_tx_fail=aa_write_rc=aa_polls=aa_detached=aa_stop_reason=aa_session_ms=0;
 sd_req=sd_resp=open_req=open_mask=setup_mask=start_mask=stop_mask=focus_req=focus_sent=sensor_req=sensor_events=input_bind=0;
 night_asked=night_now=night_changes=0;pings=audio_focus=audio_focus_last=nav_focus=voice_msgs=shutdown_req=acks=0;
 unk_count=mic_open=rx_lost=ping_sent=ping_resp=ping_last=ping_last_resp_ms=0;
 txq_len=tx_stuck=tx_stuck_state=tx_stuck_status=tx_stuck_seq=tx_batches=tx_wait_max=tx_polls=0;tx_mode=1;
 txm_n=txm_used=txm_base=0;tls_ov=29;r1_mode=1;r1_ov_last=r1_ov_changes=r1_split_msgs=r1_extra_frames=r1_pings=r1_unaligned=r1_mod512=r1_aligned=r1_nofit=r1_len_max=0;r1_len_min=0xffffffffUL;
 fr_n=rd_n=rx_bad=dec_ch=dec_fl=dec_len=dec_stream=0;live_reset();sd_name[0]=sd_brand[0]=0;
 play_present=play_started=play_wait=play_report=play_user=aa_verdict_code=0;play_exit=0xffffffffUL;
 tln_n=tln_last=vid_last_ms=vid_ack_ms=0;
 aa_t0=tr_n=tr_media=sd_rx_len=sd_tx_len=rx_140=rx_167=rx_168=rx_other=rx_last_result=rx_last_state=rx_last_status=rx_last_tick=0;
}

#include "live_aa103.c"

