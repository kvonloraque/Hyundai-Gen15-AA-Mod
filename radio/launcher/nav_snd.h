/* The sound screen (Menu, Sound): one place for what plays and how loud. Included into HyundaiNav.c (launcher).
 *
 * What plays. Our own programs (Android Auto, CarPlay, music from the card) are heard while the radio's source is Bluetooth; the
 * launcher switches the source as the radio's own voice control does (analysis\ZRODLO.md, way C, confirmed in the car 2026-12-17)
 * and tells the others to be silent. A source chosen on the radio itself (MODE, MEDIA) always wins.
 * One thing plays at a time (from 2026-12-26; "Mix" = those whose tiles are lit): what starts to play last takes the sound. The phone on Bluetooth shares
 * the output with our programs, so it is made silent while one of them has the sound - see "the phone on Bluetooth" below.
 * How loud. Android Auto, CarPlay, the music and speech: a factor in our own programs. The radio's volume itself: Lisa's "volume
 * up / down" of the voice control, the same as the knob; there is no value to read, the radio shows its own bar. */
enum {SRC_AUTO,SRC_RADIO,SRC_BT,SRC_AA,SRC_CP,SRC_MUZ,SRC_MIX,SRC_N};
#define VOL_MAX 150
static DWORD snd_owner,snd_src=99,snd_cand=99,snd_cnt,snd_want=99,snd_want_t,snd_last_radio,snd_mus_t,snd_dirty;static BOOL mus_have,mus_there,snd_mp;static BOOL snd_back;      /* mus_have = the player is installed, mus_there = and switched on; snd_back = the sound screen goes back to the player */
static BOOL snd_silent;                                            /* CarPlay has the sound, its music arrives, but it is silence */
static BYTE snd_vol[5]={100,100,100,100,15};                     /* Android Auto, CarPlay, music, speech; then the mix: bit 0 Bluetooth, 1 Android Auto, 2 CarPlay, 3 music */
static const WCHAR VOL_FILE[]=L"\\Storage Card\\HyundaiNav\\glosnosci.bin";
HANDLE OpenProcess(DWORD,BOOL,DWORD);BOOL ReadProcessMemory(HANDLE,const void*,void*,DWORD,DWORD*);BOOL PostThreadMessageW(DWORD,UINT,WPARAM,LPARAM);DWORD GetWindowThreadProcessId(HWND,DWORD*);

static DWORD radio_src(void){
 static const volatile BYTE*sb;
 if(!sb){HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,0,L"StatusBarSharedMemory");if(h){sb=(const volatile BYTE*)MapViewOfFile(h,4,0,0,0);if(!sb)CloseHandle(h);}}
 return sb?sb[0]:99;
}
/* One word of Lisa's memory (Lisa.exe of 8.2.5 to 8.2.7, the installer checks it). Only read, never written. */
NOINLINE static BOOL lisa_read(DWORD at,DWORD*v){
 HWND l=lisa();DWORD pid=0,got=0;HANDLE p;BOOL ok;if(!l)return FALSE;
 GetWindowThreadProcessId(l,&pid);p=OpenProcess(0,FALSE,pid);if(!p)p=OpenProcess(0x1F0FFF,FALSE,pid);
 if(!p)return FALSE;
 ok=ReadProcessMemory(p,(const void*)at,v,4,&got)&&got==4;CloseHandle(p);return ok;
}
/* The id of Lisa's screen thread, at 0x000E16B4. */
static DWORD lisa_thread(void){DWORD v=0,pid;return lisa_read(0x000E16B4,&v)&&v!=0xffffffffUL&&v!=GetWindowThreadProcessId(lisa(),&pid)?v:0;}
NOINLINE static void set_source(DWORD s){
 DWORD t=lisa_thread();HWND l=lisa();BOOL ok=t&&PostThreadMessageW(t,0x8062,0x52,(LPARAM)s);WCHAR m[90];
 if(!ok&&l)ok=s==5?PostMessageW(l,0x8064,0x0001008FUL,0):PostMessageW(l,0x8064,0x001B0073UL,(LPARAM)s);      /* as Bart / Barney */
 snd_want=s;snd_want_t=GetTickCount();
 m[0]=0;wcat(m,L"Sound: radio source ");wdec(m,snd_src);wcat(m,L" -> ");wdec(m,s);wcat(m,ok?L" sent":L" FAILED");note(m);
}
static BOOL mix_has(DWORD o){return snd_vol[4]>>(o-SRC_BT)&1;}
static BOOL snd_heard(DWORD o){return snd_owner==SRC_AUTO||snd_owner==o||(snd_owner==SRC_MIX&&mix_has(o));}
NOINLINE static void snd_apply(void){
 ctl->muted=!snd_heard(SRC_AA);cp->muted=!snd_heard(SRC_CP);mz->mix=snd_owner==SRC_MIX&&mix_has(SRC_MUZ);
 ctl->gain=snd_vol[0]+1UL;cp->gain=snd_vol[1]+1UL;mz->gain=snd_vol[2]+1UL;ctl->gain_voice=cp->gain_voice=snd_vol[3]+1UL;
 if(win_shown&&!music)InvalidateRect(navw,0,TRUE);                /* what plays is shown on the home screen too */
}
/* ---- the phone on Bluetooth (checked on the original code of Homer.exe and Blue.exe in the emulator, 2026-12-26) ----
 * Blue.exe plays it; the message Homer sends it, 0x8070 with 0x01030501, silences (1) or lets through (0) its music and nothing else: the
 * phone does not notice. Lisa's own "pause" to Homer (0x8064, 0x8806) does the same and asks the phone to pause when it plays; right after
 * a switch to Bluetooth it cancels the "play" that Homer sends 1.5 s later. 0x8805 = play.
 * In Blue.exe: 0x1175B0 = music let through, 0x1175AC -> connections, state 7 (offsets 0x74, 0x90) = the phone really sends sound. A phone in
 * Android Auto or CarPlay sends none, though it calls itself playing: it must not be paused, that would stop our own music. */
static BOOL hush,hush_paused,bt_ask;static DWORD hush_t,hush_last,hush_n,hush_q,bt_t,bt_live=2,bt_mode=2,src5_t,own_t,snd_last5,gone_t,seen_mus[2],same_t;
static HWND radio_app(const WCHAR*n){HWND w=FindWindowW(n,0);return w?w:FindWindowW(0,n);}
NOINLINE static void bt_read(void){
 static HWND was;static DWORD ok;HWND w=radio_app(L"BLUE");DWORD pid=0,got=0,v[3],p=0,k;HANDLE h;bt_live=bt_mode=2;if(!w)return;
 if(w!=was){was=w;ok=0;}
 GetWindowThreadProcessId(w,&pid);h=OpenProcess(0,FALSE,pid);if(!h)h=OpenProcess(0x1F0FFF,FALSE,pid);if(!h)return;
 if(!ok)ok=ReadProcessMemory(h,(const void*)0x0002C6A4,v,12,&got)&&got==12&&v[0]==0x3c080011UL&&v[1]==0x03e00008UL&&v[2]==0x8d0275b0UL?1:2;      /* only this version of Blue.exe */
 if(ok==1&&ReadProcessMemory(h,(const void*)0x001175AC,v,8,&got)&&got==8){bt_mode=v[1]!=0;p=v[0];bt_live=0;
  for(k=0x74;p&&k<=0x90;k+=0x1c)if(ReadProcessMemory(h,(const void*)(p+k),v,4,&got)&&got==4&&v[0]==7)bt_live=1;}
 CloseHandle(h);
}
NOINLINE static void bt_mute(BOOL on){HWND w=radio_app(L"BLUE");BOOL ok=w&&PostMessageW(w,0x8070,0x01030501UL,on?1:0);note(ok?on?L"Sound: Bluetooth music silenced":L"Sound: Bluetooth music let through":L"Sound: no Bluetooth program");}
NOINLINE static void bt_cmd(BOOL play){HWND w=radio_app(L"HOMER");BOOL ok=w&&PostMessageW(w,0x8064,play?0x8805UL:0x8806UL,0);note(ok?play?L"Sound: play sent to the Bluetooth phone":L"Sound: pause sent to the Bluetooth phone":L"Sound: no HOMER window");}
static void snd_set(DWORD o,const WCHAR*why);static DWORD snd_now(void);
/* ---- the same phone on the cable and on Bluetooth ----
 * While Android Auto has a media channel, the phone sends all its music there, whatever is chosen here. "Bluetooth" for such a phone therefore means a
 * session without that channel (service: sd_bt), "Android" one with it. With the phone app the service makes a new session at once; without it one session
 * lasts as long as the cable is plugged in, so the choice waits for that. Remembered. That it is the same phone shows when "play" sent over Bluetooth
 * starts the music in Android Auto and nothing comes over Bluetooth. */
static const WCHAR MBT_FILE[]=L"\\Storage Card\\HyundaiNav\\muzyka_przez_bluetooth.txt";static DWORD mbt_play,mbt_live_t,mbt_was;static const WCHAR*mbt_shown;
static void small_file(const WCHAR*f,BOOL on);
NOINLINE static void mbt_set(BOOL on){ctl->music_bt=on;small_file(MBT_FILE,on);note(on?L"Android Auto: the phone's music goes over Bluetooth":L"Android Auto: the phone's music goes over the cable");}
NOINLINE static BOOL mbt_waits(void){return (ctl->music_bt!=0)!=(ctl->music_bt_on!=0)&&(ctl->cable?ctl->state==CAR_LIVE:ctl->state>=CAR_PREPARE&&ctl->state<=CAR_RETRY);}
NOINLINE static const WCHAR*mbt_text(void){
 if(mbt_waits())return ctl->cable?ctl->music_bt?TR(L"Odlacz i podlacz telefon: zagra przez Bluetooth.",L"Unplug and replug the phone: it will use Bluetooth."):TR(L"Odlacz i podlacz telefon: zagra przez Android Auto.",L"Unplug and replug the phone: it will use the cable."):
  ctl->music_bt?TR(L"Przelaczam muzyke telefonu na Bluetooth...",L"Moving the phone's music to Bluetooth..."):TR(L"Przelaczam muzyke telefonu na Android Auto...",L"Moving the phone's music to Android Auto...");
 return ctl->music_bt_on&&ctl->state==CAR_LIVE&&snd_owner==SRC_BT?TR(L"Telefon z Android Auto gra przez Bluetooth.",L"The Android Auto phone plays over Bluetooth."):0;
}
/* Is the phone of this source still there? A short break (connecting again) does not count. */
static BOOL snd_phone(DWORD o){NAVCTL*c=o==SRC_AA?ctl:cp;return c->state>=CAR_PREPARE&&c->state<=CAR_LIVE;}
static BOOL snd_flows(DWORD o){DWORD t;if(o==SRC_MUZ)return mz->playing!=0;t=(o==SRC_AA?ctl:cp)->music_t;return t&&GetTickCount()-t<3000;}
static void bt_yield(const WCHAR*why){if(snd_owner==SRC_MUZ||snd_owner==SRC_MIX)mz->cmd_pause++;snd_set(SRC_BT,why);}
static void bt_tick(void){
 DWORD now=GetTickCount();BOOL mix=snd_owner==SRC_MIX,want=snd_src==5&&(snd_owner==SRC_AA||snd_owner==SRC_CP||snd_owner==SRC_MUZ||(mix&&!mix_has(SRC_BT))),flows;
 if((!want&&!hush)||(want==hush&&now-bt_t<300))return;
 bt_t=now;bt_read();
 if(!want){                                                       /* Bluetooth may be heard again; it plays on when it played before or was chosen */
  hush=FALSE;if(snd_src==5){if(bt_live==1)bt_mute(FALSE);else if(bt_ask||hush_paused)bt_cmd(TRUE);else bt_mute(FALSE);}bt_ask=hush_paused=FALSE;return;}
 if(!hush){
  hush=TRUE;hush_paused=FALSE;hush_t=hush_last=hush_q=now;hush_n=0;
  if(now-src5_t<1400)bt_cmd(FALSE);else bt_mute(TRUE);return;}               /* just switched: the "play" of the radio is cancelled as well */
 if((snd_owner==SRC_AA||(mix&&mix_has(SRC_AA)&&snd_phone(SRC_AA)))&&(ctl->music_bt_on||ctl->state!=CAR_LIVE))hush_t=now;       /* its phone is just moving its music from Bluetooth to the cable: no pause */
 flows=mix||snd_flows(snd_owner);                                  /* a mix without Bluetooth was chosen by hand: it stays, also when nothing plays */
 /* its music does not play, but the phone on Bluetooth does: that is what the driver wants to hear */
 if(bt_live==1&&!flows&&now-own_t>8000&&now-hush_t>5000&&(!hush_paused||now-hush_last>6000)){bt_yield(L"the Bluetooth phone plays, the other one does not");return;}
 /* Another phone sends its music: it should pause, not play in silence. After 5 s, because a phone just connected by cable stops sending only after a while. */
 if(bt_live==1&&!hush_paused&&now-hush_t>5000){hush_paused=TRUE;hush_last=now;bt_cmd(FALSE);return;}
 if(bt_mode==2&&hush_n<2&&now-hush_t>2500*(hush_n+1)){hush_n++;bt_mute(TRUE);return;}      /* state not readable: once more, in case the radio let it through */
 if(bt_mode==1&&now-hush_last>700){                                 /* the radio let it through again: after a call, or "play" pressed on its screen */
  if(now-hush_q>15000){hush_q=now;hush_n=0;}
  hush_last=now;hush_n++;
  if(bt_live==1&&now-own_t>8000&&hush_n>2){bt_yield(L"play pressed on the radio's Bluetooth screen");return;}
  if(bt_live==1){hush_paused=TRUE;bt_cmd(FALSE);}else bt_mute(TRUE);}
}
NOINLINE static void snd_set(DWORD o,const WCHAR*why){WCHAR m[90];if(o==snd_owner)return;snd_owner=o;m[0]=0;wcat(m,L"Sound: choice ");wdec(m,o);wcat(m,L", ");wcat(m,why);note(m);own_t=GetTickCount();if(o==SRC_AA||o==SRC_CP)snd_last5=o;else if(o==SRC_BT||o==SRC_MUZ)snd_last5=0;snd_apply();}
static DWORD mus_err;
NOINLINE static BOOL music_start(void){
 PROCESS_INFORMATION pi;BOOL ok;WCHAR m[60];if(FindWindowW(MUZ_CLASS,0))return TRUE;
 ok=CreateProcessW(MUZ_EXE,0,0,0,FALSE,0,0,0,0,&pi);if(ok){CloseHandle(pi.thread);CloseHandle(pi.process);}
 if(ok){note(L"Music player started");return TRUE;}
 mus_err=GetLastError();m[0]=0;wcat(m,L"Music player FAILED to start, error ");wdec(m,mus_err);note(m);hint_on=3;hint_t=GetTickCount();apply();return FALSE;      /* said on the menu and on the sound screen for 5 s */
}
static void music_show(void){
 if(!music_start())return;
 page=P_HOME;nav_on=TRUE;menu=FALSE;hint_on=0;music=TRUE;apply();to_lisa(CMD_SCREEN_CHANGED,SCREEN_ID);
}
NOINLINE static void snd_choose(DWORD o){
 if(o==SRC_MUZ&&!music_start())return;
 if(o==SRC_AA&&ctl->music_bt){mbt_set(FALSE);mbt_play=0;if(ctl->cable&&ctl->music_bt_on&&snd_phone(SRC_AA))return;}      /* still on Bluetooth until the cable is pulled out */
 if(o==SRC_BT&&mbt_waits()&&ctl->cable&&ctl->music_bt)return;
 if(o==SRC_BT&&!ctl->music_bt&&ctl->music_bt_on&&ctl->cable&&snd_phone(SRC_AA))mbt_set(TRUE);                            /* changed one's mind before pulling it out */
 if(o!=SRC_MUZ&&!(o==SRC_MIX&&mix_has(SRC_MUZ))&&o!=SRC_AUTO&&FindWindowW(MUZ_CLASS,0))mz->cmd_pause++;
 if(o==SRC_BT&&snd_src==5){bt_ask=TRUE;if(!hush&&snd_owner!=SRC_BT)bt_cmd(TRUE);}
 same_t=o==SRC_BT&&!ctl->music_bt_on&&snd_phone(SRC_AA)?GetTickCount()|1:0;
 snd_set(o,L"by the user");
 if(o==SRC_MUZ){if(!mz->playing){mz->cmd_play++;snd_mus_t=GetTickCount()|1;}}       /* the player switches the source and pauses the others itself */
 else if(o==SRC_RADIO){if(snd_src==5||snd_src>6)set_source(snd_last_radio);}
 else if(o!=SRC_AUTO&&snd_src!=5)set_source(5);
}
/* The mix: one source more or less, never none. */
static BOOL snd_there(DWORD o);static DWORD snd_solo;                /* what played alone before the mix */
static void mix_toggle(DWORD o){
 DWORD i;BOOL any=FALSE;snd_vol[4]^=1<<(o-SRC_BT);for(i=SRC_BT;i<SRC_MIX;i++)if(snd_there(i)&&mix_has(i))any=TRUE;
 if(!any){snd_vol[4]^=1<<(o-SRC_BT);return;}
 {WCHAR s[60];s[0]=0;wcat(s,L"Mix: sources ");wdec(s,snd_vol[4]);note(s);}
 if(o==SRC_MUZ&&!mix_has(o)&&snd_owner==SRC_MIX&&FindWindowW(MUZ_CLASS,0))mz->cmd_pause++;
 snd_dirty=GetTickCount()|1;snd_apply();
}
/* The mix is switched off: what played alone before it, if it is still there; otherwise the first of the mix that plays or is there. */
static DWORD mix_end(void){
 DWORD o=snd_solo,i;if(o>=SRC_BT&&o<SRC_MIX&&snd_there(o)&&((o!=SRC_AA&&o!=SRC_CP)||snd_phone(o)))return o;
 for(i=SRC_AA;i<SRC_MIX;i++)if(snd_there(i)&&mix_has(i)&&(i==SRC_MUZ?mz->playing!=0:snd_phone(i)))return i;
 return SRC_BT;
}
/* The sound screen. While the mix is on, its tile switches it off and the tiles of the sources add them or take them out (car 2026-12-28: a second screen for
 * that was confusing). The radio can not be mixed: its tile ends the mix. */
NOINLINE static void snd_tile(DWORD o){
 if(snd_owner==SRC_MIX&&o>SRC_RADIO){if(o!=SRC_MIX){mix_toggle(o);return;}o=mix_end();}
 else if(o==SRC_MIX){DWORD i;snd_solo=snd_now();for(i=SRC_BT;i<SRC_MIX&&!(snd_there(i)&&mix_has(i));i++);if(i==SRC_MIX)snd_vol[4]=15;}      /* nothing of it is there any more: everything */
 snd_choose(o);
}
/* Music from the phone on the cable has just started. With the source on Bluetooth it takes the sound. While the radio plays something else it
 * does so only when the user pressed play on its picture; a phone that starts by itself after connecting stays silent. */
static void snd_started(DWORD o,NAVCTL*c){
 note(o==SRC_AA?L"Music started: Android Auto":L"Music started: CarPlay");
 if(snd_owner==SRC_MIX?mix_has(o)||!c->music_user:snd_owner==o)return;                                /* left out of the mix: only "play" pressed on its picture gives it the sound */
 if(snd_src==5||c->music_user){
  if(same_t&&o==SRC_AA&&GetTickCount()-same_t<8000){                                                    /* Bluetooth chosen, and the same phone answered over the cable */
   bt_read();if(bt_live==1)return;                                                                      /* no: another phone plays over Bluetooth, as chosen */
   same_t=0;mbt_set(TRUE);
   if(!ctl->cable){mbt_play=GetTickCount()|1;mbt_live_t=0;return;}}
  if(FindWindowW(MUZ_CLASS,0)&&mz->playing)mz->cmd_pause++;
  snd_set(o,L"its music started");if(snd_src!=5)set_source(5);
 }else if(snd_src<=6)snd_set(SRC_RADIO,L"the radio plays, the phone stays silent");
}
/* The volumes in the log: a source turned down to 0 % looks like a fault of the sound (car 2026-12-31, CarPlay played and nobody knew how loud). */
NOINLINE static void vol_note(void){WCHAR m[110];m[0]=0;wcat(m,L"Volumes: Android Auto ");wdec(m,snd_vol[0]);wcat(m,L", CarPlay ");wdec(m,snd_vol[1]);wcat(m,L", music ");wdec(m,snd_vol[2]);wcat(m,L", speech ");wdec(m,snd_vol[3]);note(m);}
NOINLINE static void snd_tick(void){
 DWORD s=radio_src(),now=GetTickCount();
 if(s!=snd_cand){snd_cand=s;snd_cnt=0;}else if(snd_cnt<3)snd_cnt++;
 else if(s!=snd_src&&s<=6){                                       /* traffic news and mute are passing states */
  BOOL ours=s==snd_want||snd_src>6||(snd_owner==SRC_MUZ&&(s==5||s==3));
  if(s!=5)snd_last_radio=s;else if(snd_src<=6)src5_t=now;
  snd_src=s;
  if(s==snd_want)snd_want=99;
  if(!ours){if(s!=5)snd_set(SRC_RADIO,L"the source was changed on the radio");else if(snd_last5&&snd_phone(snd_last5))snd_set(snd_last5,L"back to the source, the phone on the cable had it");else snd_set(SRC_BT,L"the source was changed on the radio");}
  snd_apply();
 }
 if(snd_want!=99&&now-snd_want_t>5000){
  note(L"Sound: the radio did not take the source");if(snd_want==5&&nav_on&&!menu&&!ctl->audio_mode){hint_on=2;hint_t=now;apply();}
  snd_want=99;}
 if(ctl->music_n!=seen_mus[0]){seen_mus[0]=ctl->music_n;snd_started(SRC_AA,ctl);}
 if(cp->music_n!=seen_mus[1]){seen_mus[1]=cp->music_n;snd_started(SRC_CP,cp);}
 if((snd_owner==SRC_AA||snd_owner==SRC_CP)&&!snd_phone(snd_owner)){if(!gone_t)gone_t=now|1;else if((LONG)(now-gone_t)>12000){gone_t=0;snd_set(SRC_AUTO,L"the phone is gone");}}else gone_t=0;
 bt_tick();
 if((ctl->music_bt_on!=0)!=mbt_was){
  mbt_was=!mbt_was;
  if(mbt_was){if(snd_owner==SRC_AA)snd_set(SRC_BT,L"its phone sends the music over Bluetooth now");}
  else if(snd_owner==SRC_BT)snd_set(SRC_AA,L"its phone sends the music over the cable now");}
 if(mbt_play){                                                                                          /* the new session is there: the music goes on */
  if(!ctl->music_bt_on||ctl->state!=CAR_LIVE)mbt_live_t=0;else if(!mbt_live_t)mbt_live_t=now|1;
  else if((LONG)(now-mbt_live_t)>3000){mbt_play=0;bt_read();if(bt_live!=1&&snd_owner==SRC_BT&&snd_src==5)bt_cmd(TRUE);}
  if((LONG)(now-mbt_play)>60000)mbt_play=0;}                                                            /* signed: it may have been set later than "now" was read */
 {const WCHAR*x=mbt_text();if(x!=mbt_shown){mbt_shown=x;if(page==P_SND&&win_shown)InvalidateRect(navw,0,TRUE);}}
 if((mz->playing!=0)!=snd_mp){
  snd_mp=!snd_mp;
  if(snd_mp){snd_mus_t=0;if(snd_owner!=SRC_MIX||!mix_has(SRC_MUZ))snd_set(SRC_MUZ,L"music from the card plays");}
  else if(snd_owner==SRC_MUZ)snd_set(SRC_AUTO,L"music from the card stopped");}
 if(snd_mus_t&&(LONG)(now-snd_mus_t)>8000){snd_mus_t=0;if(snd_owner==SRC_MUZ){snd_set(SRC_AUTO,L"the player has nothing to play");music_show();}}     /* choose a song */
 {BOOL q=snd_owner==SRC_CP&&cp->quiet&&snd_flows(SRC_CP);if(q!=snd_silent){snd_silent=q;note(q?L"Sound: the iPhone sends silence":L"Sound: no silence from the iPhone any more");if(page==P_SND&&win_shown)InvalidateRect(navw,0,TRUE);}}
 if(snd_dirty&&(LONG)(now-snd_dirty)>2000){HANDLE h=CreateFileW(VOL_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);DWORD n;snd_dirty=0;if(h!=INVALID_HANDLE_VALUE){WriteFile(h,snd_vol,5,&n,0);CloseHandle(h);}vol_note();}
}
/* Settings: the music player is optional. Switched off it has no tile, no source and no volume; its files and its place in the music stay. */
static const WCHAR MUS_OFF[]=L"\\Storage Card\\HyundaiNav\\muzyka_wylaczona.txt";
static void mus_switch(void){
 mus_there=!mus_there;small_file(MUS_OFF,!mus_there);note(mus_there?L"Music player: on":L"Music player: off");
 if(!mus_there){if(FindWindowW(MUZ_CLASS,0))mz->cmd_pause++;if(snd_owner==SRC_MUZ)snd_set(SRC_AUTO,L"the music player was switched off");}
 InvalidateRect(navw,0,TRUE);
}
static void snd_start(void){
 HANDLE h=CreateFileW(VOL_FILE,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);BYTE v[5];DWORD n=0,i;
 if(h!=INVALID_HANDLE_VALUE){if(ReadFile(h,v,5,&n,0)&&n>=4){for(i=0;i<4;i++)if(v[i]<=VOL_MAX)snd_vol[i]=(BYTE)(v[i]/10*10);if(n==5&&v[4]&15)snd_vol[4]=v[4]&15;}CloseHandle(h);vol_note();}
 for(i=0;i<3;i++)if(!snd_vol[i])snd_vol[i]=100;                   /* a music source at 0 % does not outlive a restart: to silence one there is the choice of the source */
 mus_have=GetFileAttributesW(MUZ_EXE)!=0xffffffffUL;mus_there=mus_have&&GetFileAttributesW(MUS_OFF)==0xffffffffUL;snd_mp=mz->playing!=0;seen_mus[0]=ctl->music_n;seen_mus[1]=cp->music_n;snd_owner=SRC_AUTO;snd_apply();
}
