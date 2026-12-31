/* USB103 v7: live Android Auto picture and touch. Included at the end of
 * aa103.c. The player (HyundaiPlay103.exe "live G") runs next to this session
 * and is fed through the shared ring of live103.h:
 *  - every video access unit goes in as soon as it is complete (codec config
 *    prepended, SPS level 3.1 -> 3.0, start at the first IDR);
 *  - touches come back and go to the phone as InputEventIndication (ch 1).
 * G = geometry: 0 = video at y 48, 800x432 under a close bar (Stage27 layout,
 * proven), 1 = full screen 800x480 (no bar; ends when the phone is unplugged). */
static HANDLE live_map;static LIVE*live;static PROCESS_INFORMATION live_pi;
static DWORD live_idr_seen,live_need_idr,live_put_fail,live_au_in,live_au_big;
static DWORD live_touch_fail,live_touch_by_action[3],live_play_exit=0xffffffffUL,live_play_wait;
static DWORD live_fed,live_last_x,live_last_y,live_t_first,live_t_last;
static BYTE live_cfg[1024],live_buf[HAA_MAX_RECORD+1024];static DWORD live_cfg_len;

static DWORD pv64(BYTE*o,DWORD p,DWORD lo,DWORD hi){
 do{BYTE b=(BYTE)(lo&0x7f);lo=(lo>>7)|(hi<<25);hi>>=7;if(lo||hi)b|=0x80;o[p++]=b;}while(lo||hi);return p;
}
static void mul64(DWORD a,DWORD b,DWORD*lo,DWORD*hi){
 DWORD al=a&0xffff,ah=a>>16,bl=b&0xffff,bh=b>>16,ll=al*bl,lh=al*bh,hl=ah*bl,hh=ah*bh,mid;
 mid=(ll>>16)+(lh&0xffff)+(hl&0xffff);*lo=(ll&0xffff)|(mid<<16);*hi=hh+(lh>>16)+(hl>>16)+(mid>>16);
}
static DWORD live_scan(BYTE*p,DWORD n){
 DWORD i,t;
 for(i=0;i+3<n;i++){
  if(p[i]||p[i+1]||p[i+2]!=1)continue;
  t=p[i+3]&0x1f;
  if(t==7&&i+6<n&&p[i+6]==31)p[i+6]=30;
  if(t==5)return 1;
  if(t==1)return 0;
  i+=3;
 }
 return 0;
}
static void live_config(const BYTE*p,DWORD n){if(n<=sizeof(live_cfg)){mcopy(live_cfg,p,n);live_cfg_len=n;}}
static DWORD live_waiting(void){return live?live->vw-live->vr:0;}        /* picture bytes the player has not taken yet */
static void live_au(const BYTE*p,DWORD n){
 DWORD total,idr;
 if(!live||!n)return;
 live_au_in++;total=live_cfg_len+n;
 if(total>sizeof(live_buf)){live_au_big++;live_need_idr=1;return;}
 mcopy(live_buf,live_cfg,live_cfg_len);mcopy(live_buf+live_cfg_len,p,n);
 idr=live_scan(live_buf,total);
 if(!live_idr_seen){if(!idr)return;live_idr_seen=1;}
 if(live_need_idr){if(!idr){live->au_dropped++;return;}live_need_idr=0;}
 if(live_put(live,live_buf,total,idr))live_cfg_len=0;
 else{live->au_dropped++;live_put_fail++;live_need_idr=1;}
}
static BOOL live_start(void){
 WCHAR exe[MAX_PATH],rep[MAX_PATH],cmd[16];BYTE*h;DWORD i;
 add(L"\r\n=== LIVE VIEW START ===\r\n");field(L"Live geometry (0=bar+800x432, 1=full 800x480): ",live_geom);
 live_map=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(LIVE),LIVE_MAP_NAME);
 field(L"Live mapping: ",live_map!=NULL);field(L"Live mapping last error: ",GetLastError());
 if(!live_map){checkpoint();return FALSE;}
 live=(LIVE*)MapViewOfFile(live_map,FILE_MAP_WRITE,0,0,0);field(L"Live view: ",live!=NULL);
 if(!live){CloseHandle(live_map);live_map=NULL;checkpoint();return FALSE;}
 h=(BYTE*)live;for(i=0;i<sizeof(LIVE)-LIVE_VIDEO_BYTES;i++)h[i]=0;
 live->version=LIVE_VERSION;live->geometry=live_geom;live->size=sizeof(LIVE);live->diag_state=1;live->diag_beat=GetTickCount();
 live->magic=LIVE_MAGIC;
 sibling(exe,L"HyundaiPlay103.exe");sibling(rep,L"HyundaiPlay103-report.txt");DeleteFileW(rep);
 cp(cmd,L"live 0");cmd[5]=(WCHAR)(L'0'+live_geom);if(car_mode)cp(cmd+6,L" car");
 live_pi.hProcess=live_pi.hThread=NULL;
 live_started=CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,NULL,&live_pi);
 field(L"Live player started: ",live_started);if(!live_started)field(L"Live player start error: ",GetLastError());
 checkpoint();return live_started;
}
/* v13 touch log: every touch sent (or not) during the session, for the report. */
#define TL_MAX 400
static DWORD tl_n,tl[TL_MAX][6];             /* ms since session start, action, x, y, lag player->send ms, sent */
static DWORD tl_down,tl_dx,tl_dy,tl_down_tick,tl_moved,tl_jitter,tl_taps,tl_tap_ms_max,tl_lag_max;
/* v13 jitter filter: the radio's touch panel wobbles a few pixels while the finger rests. Android turns a tap
 * whose pointer moves beyond its touch slop (~7 px at 140 dpi) into a scroll, so buttons never fire while
 * dragging the map still works (car test 2026-12-11). Moves within TL_SLOP of the press point are held back
 * until the finger really moves; a release without real movement is sent at the press point. */
#define TL_SLOP 10
static DWORD tl_absd(DWORD a,DWORD b){return a>b?a-b:b-a;}
static void live_send_touch(DWORD action,DWORD x,DWORD y,DWORD tick){
 BYTE o[48],c[24],l[16];DWORD nl,nc,p,lo,hi,now=GetTickCount(),ok,lag;
 nl=pf(l,0,1,x);nl=pf(l,nl,2,y);nl=pf(l,nl,3,0);                  /* TouchLocation x, y, pointer 0 */
 nc=pm(c,0,1,l,nl);nc=pf(c,nc,2,0);nc=pf(c,nc,3,action);          /* TouchEvent: location, action index, action */
 mul64(tick,1000000UL,&lo,&hi);                                     /* timestamp in ns */
 o[0]=0x08;p=pv64(o,1,lo,hi);p=pm(o,p,3,c,nc);                   /* field 1 timestamp (varint), 3 touch_event */
 ok=sess_send(1,0,0x8001,o,p);lag=GetTickCount()-tick;if(lag>tl_lag_max)tl_lag_max=lag;
 if(tl_n<TL_MAX){DWORD*e=tl[tl_n];e[0]=now-aa_t0;e[1]=action;e[2]=x;e[3]=y;e[4]=lag;e[5]=ok;}tl_n++;
 if(ok){live_touch_sent++;if(action<3)live_touch_by_action[action]++;
  live_last_x=x;live_last_y=y;if(!live_t_first)live_t_first=tick;live_t_last=tick;}
 else live_touch_fail++;
}
/* A key of the car, down or up: InputEventIndication field 4 (buttons) { key code, pressed, meta, long press }. */
static DWORD key_sent,key_failed;
static void live_send_key(DWORD code,DWORD down){
 BYTE o[48],c[24],b[16];DWORD nb,nc,p,lo,hi;
 nb=pf(b,0,1,code);nb=pf(b,nb,2,down);nb=pf(b,nb,3,0);nb=pf(b,nb,4,0);nc=pm(c,0,1,b,nb);
 mul64(GetTickCount(),1000000UL,&lo,&hi);o[0]=0x08;p=pv64(o,1,lo,hi);p=pm(o,p,4,c,nc);
 if((open_mask&2)&&sess_send(1,0,0x8001,o,p))key_sent++;else key_failed++;
}
/* Every session loop: heartbeat and touches from the player to the phone. */
static void live_pump(void){
 LIVE_TOUCH t;
 if(!live)return;
 live->diag_beat=GetTickCount();
 while(live_touch_get(live,&t)){
  if(!(open_mask&2)){live_touch_fail++;continue;}
  if(t.action==0){tl_down=1;tl_dx=t.x;tl_dy=t.y;tl_down_tick=t.tick;tl_moved=0;}
  else if(t.action==2&&tl_down&&!tl_moved){
   if(tl_absd(t.x,tl_dx)<TL_SLOP&&tl_absd(t.y,tl_dy)<TL_SLOP){tl_jitter++;continue;}
   tl_moved=1;
  }else if(t.action==1&&tl_down){
   tl_down=0;
   if(!tl_moved){tl_taps++;if(t.tick-tl_down_tick>tl_tap_ms_max)tl_tap_ms_max=t.tick-tl_down_tick;
    if(tl_absd(t.x,tl_dx)<TL_SLOP&&tl_absd(t.y,tl_dy)<TL_SLOP){t.x=tl_dx;t.y=tl_dy;}}
  }
  live_send_touch(t.action,t.x,t.y,t.tick);
 }
}
static void live_touch_report(void){
 DWORD i;
 field(L"Taps (press+release without real movement): ",tl_taps);field(L"Longest tap (ms): ",tl_tap_ms_max);
 field(L"Jitter moves held back (within 10 px of the press): ",tl_jitter);field(L"Longest delay player->send (ms): ",tl_lag_max);
 add(L"--- TOUCH LOG (ms, action 0 press/1 release/2 drag, x, y, delay ms, sent) ---\r\n");
 for(i=0;i<tl_n&&i<TL_MAX;i++){DWORD*e=tl[i];dec(e[0]);add(L" ");dec(e[1]);add(L" ");dec(e[2]);add(L" ");dec(e[3]);add(L" ");dec(e[4]);add(L" ");dec(e[5]);nl();}
 field(L"Touch log entries (incl. not listed): ",tl_n);
}
static BOOL live_player_gone(void){
 return live_started&&WaitForSingleObject(live_pi.hProcess,0)==WAIT_OBJECT_0;
}
static void live_stop(void){
 DWORD rc;
 if(!live)return;
 live->diag_state=2;
 add(L"\r\n=== LIVE VIEW ===\r\n");
 if(live_started){
  rc=WaitForSingleObject(live_pi.hProcess,15000);live_play_wait=rc;field(L"Live player wait result: ",rc);
  if(rc)field(L"Live player terminated after timeout: ",TerminateProcess(live_pi.hProcess,22));
  if(!GetExitCodeProcess(live_pi.hProcess,&live_play_exit))live_play_exit=0xffffffffUL;hf(L"Live player exit code: ",live_play_exit);
  CloseHandle(live_pi.hThread);CloseHandle(live_pi.hProcess);
 }
 field(L"Live geometry: ",live_geom);field(L"Player state (1 running,2 user closed,3 failed): ",live->play_state);
 field(L"Video access units from phone: ",live_au_in);field(L"Access units into ring: ",live->au_written);
 field(L"Access units fed to decoder: ",live->au_fed);field(L"Decoder feed failures: ",live->au_fail);
 field(L"Access units dropped (ring full / waiting for IDR): ",live->au_dropped);field(L"Ring full events: ",live_put_fail);
 field(L"Access units too large: ",live_au_big);field(L"Largest access unit in ring: ",live->au_bytes_max);field(L"Ring fill max (bytes): ",live->fill_max);
 field(L"Longest gap between decoder feeds (ms): ",live->feed_gap_max);
 field(L"Touches from player: ",live->tw);field(L"Touches sent to phone: ",live_touch_sent);field(L"Touches not sent: ",live_touch_fail);
 field(L" press: ",live_touch_by_action[0]);field(L" release: ",live_touch_by_action[1]);field(L" drag: ",live_touch_by_action[2]);
 field(L"Touches lost (ring full): ",live->touch_lost);field(L"Last touch x: ",live_last_x);field(L"Last touch y: ",live_last_y);
 field(L"Touch time span (ms): ",live_t_last-live_t_first);live_touch_report();checkpoint();
 live_fed=live->au_fed;
 UnmapViewOfFile(live);CloseHandle(live_map);live=NULL;live_map=NULL;
 merge_player_report();
 live_user_video=(DWORD)MessageBoxW(NULL,L"Czy na ekranie radia byl obraz z telefonu NA ZYWO (zmienial sie razem z telefonem)?",L"Diag103 - pytanie 1/2",MB_YESNO);
 live_user_touch=(DWORD)MessageBoxW(NULL,L"Czy dotyk na ekranie radia sterowal Android Auto (np. przyciski, przewijanie)?",L"Diag103 - pytanie 2/2",MB_YESNO);
 field(L"User saw live video (6=yes,7=no): ",live_user_video);field(L"User: touch worked (6=yes,7=no): ",live_user_touch);checkpoint();
}
static void live_reset(void){
 live_started=live_idr_seen=live_need_idr=live_put_fail=live_au_in=live_au_big=0;
 live_touch_sent=live_touch_fail=live_touch_by_action[0]=live_touch_by_action[1]=live_touch_by_action[2]=0;
 live_play_exit=0xffffffffUL;live_play_wait=live_user_video=live_user_touch=live_last_x=live_last_y=live_t_first=live_t_last=0;
 live_cfg_len=live_fed=0;
 tl_n=tl_down=tl_dx=tl_dy=tl_down_tick=tl_moved=tl_jitter=tl_taps=tl_tap_ms_max=tl_lag_max=0;
}
