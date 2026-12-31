/* HyundaiNav - stage 2 NAV/MAP-button launcher for the Hyundai i40 GEN15 radio (fw 8.2.6).
 *
 * Built several times from this file (build.ps1): NAV_MODE 1 = launcher (installed as \Storage Card\LGENavi\eXpedi_CE.exe),
 * 8 = NavInstall.exe of a release (Android Auto, CarPlay, launcher), 9 = DodatkiInstall.exe (extras: music player, maps of the factory
 * navigation), 3 = NavRestore.exe, 6 = CarPlayUsun.exe, 4 = TloInstall.exe; 2, 5 and 7 = the separate installers they were made from.
 *
 * Lisa.exe (radio main program) starts the navigation at boot and talks to it (from Lisa.exe GEN15):
 *  - finds it with FindWindowW(L"LGENavi") (process table at 0x755a4, entry 0x14);
 *  - Lisa -> nav: message 0x806C, wParam = command, lParam = argument; posted, except 0x0E (ignition off)
 *    which is sent; commands seen in the code: 1 NAV key, 2 other key, 0x48 show the navigation screen
 *    (ChangetoNavScreen waits up to 3 s for "screen changed"), many others (logged here);
 *  - nav -> Lisa: PostMessage(FindWindowW(L"LISA"), 0x8321, command, lParam); 0x1F EXEC_SUCCESS (stops
 *    Lisa's 30 s "navigation failed" timer), 0x24 READY_TO_DIE, 0x27 SCREEN_CHANGED (lParam = screen id,
 *    not 310/358; sets Lisa's event, Lisa hides its own screens).
 *  - "Go Out" (Snowball.exe service menu): start \Windows\explorer.exe and post LISA 0x8064 with
 *    wParam = (7 << 16) | 0x700A (CmnMsg format: sender SNOWBALL, IDM_SNOWBALL_LISA_CLOSE_ALL_APPLICATIONS).
 *  - 0x35 (1/0) rear view camera on/off, 0x30 (1/0) phone call on/off, 0x29 display off, 0x2B sleep.
 * Stage 2: the MAP key shows Android Auto at once. The service (HyundaiDiag103.exe "car", newest \Storage Card\
 * Hyundai1xx with CAR.txt) is started by the first MAP press - never at boot, so a fault in it cannot stop the radio
 * from starting - and keeps running in the background; other keys, the camera and calls only take the picture away.
 * CarPlay (iPhone): a second service, \Storage Card\HyundaiCP\HyundaiCarPlay.exe "car", with its own control block of the same
 * layout. It is started after the Android Auto one, whose driver wants to register first; the screen shows the one with a phone.
 * Shared state: src/navctl.h. Log: \Storage Card\HyundaiNav\nav_log.txt (sent to the phone with the reports). */
#include "windows.h"
#include "ui.h"
#include "navctl.h"
#include "muzctl.h"
#ifndef NAV_MODE
#define NAV_MODE 1
#endif
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);HWND FindWindowW(const WCHAR*,const WCHAR*);BOOL SetForegroundWindow(HWND);
BOOL MoveFileW(const WCHAR*,const WCHAR*);BOOL CopyFileW(const WCHAR*,const WCHAR*,BOOL);BOOL DeleteFileW(const WCHAR*);
BOOL CreateDirectoryW(const WCHAR*,void*);DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);DWORD GetFileSize(HANDLE,DWORD*);
void*memset(void*,int,size_t);
typedef struct {WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds;} SYSTEMTIME;
void GetLocalTime(SYSTEMTIME*);
typedef struct {DWORD dwData,cbData;const BYTE*lpData;} COPYDATASTRUCT;
#define OPEN_ALWAYS 4
#define WM_MOUSEMOVE 512
#define WM_LBUTTONDOWN 513
#define CREATE_ALWAYS 2

/* Installers and restore programs up to test version / 0.7.3 look for the marker only in files up to 64 KB and leave a larger one alone ("not the launcher"). From
 * test version the package brings its own NavRestore.exe and puts it on the radio, so the launcher may be larger (test_nav.py launcher_size); it is still built small. */
#define NOINLINE __attribute__((noinline))
/* Marker the installer and the restore program look for (only our own file is ever replaced/removed). */
static const WCHAR nav_marker[]=L"HYUNDAI-NAV-LAUNCHER-4";
static const WCHAR NAV_DIR[]=L"\\Storage Card\\LGENavi";
static const WCHAR NAV_EXE[]=L"\\Storage Card\\LGENavi\\eXpedi_CE.exe";
static const WCHAR NAV_ORIG[]=L"\\Storage Card\\LGENavi\\eXpedi_CE.orig.exe";
static const WCHAR OWN_DIR[]=L"\\Storage Card\\HyundaiNav";
/* Language of the texts on the screen: English while this file exists, otherwise Polish (logs are always English). */
static const WCHAR EN_FILE[]=L"\\Storage Card\\HyundaiNav\\english.txt";static BOOL en;
#define TR(p,e) (en?(e):(p))
static void set_english(BOOL on){
 HANDLE h;en=on;
 if(on){h=CreateFileW(EN_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(EN_FILE);
}

/* ---- text helpers (no CRT) ---- */
static DWORD wlen(const WCHAR*s){DWORD n=0;while(s[n])n++;return n;}
static void wcpy(WCHAR*d,const WCHAR*s){while((*d++=*s++)!=0);}
NOINLINE static void wcat(WCHAR*d,const WCHAR*s){wcpy(d+wlen(d),s);}
static BOOL weq(const WCHAR*a,const WCHAR*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
NOINLINE static void wdec(WCHAR*d,DWORD n){WCHAR r[12];DWORD i=0;do{r[i++]=(WCHAR)(L'0'+n%10);n/=10;}while(n);d+=wlen(d);while(i)*d++=r[--i];*d=0;}
static void whex(WCHAR*d,DWORD n){static const WCHAR x[]=L"0123456789ABCDEF";int i;d+=wlen(d);*d++=L'0';*d++=L'x';for(i=28;i>=0;i-=4)*d++=x[(n>>i)&15];*d=0;}
static void wdec2(WCHAR*d,DWORD n){if(n<10)wcat(d,L"0");wdec(d,n);}

/* ---- log / report file (UTF-16 with BOM), append ---- */
static HANDLE logh=INVALID_HANDLE_VALUE;
static void log_open(const WCHAR*p,BOOL append){
 DWORD w;static const WCHAR bom=0xfeff;
 logh=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,append?OPEN_ALWAYS:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE)return;
 if(append&&GetFileSize(logh,0)>1000000){CloseHandle(logh);logh=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(logh==INVALID_HANDLE_VALUE)return;}
 if(SetFilePointer(logh,0,0,2)==0)WriteFile(logh,&bom,2,&w,0);
}
static void log_line(const WCHAR*s){
 WCHAR t[48];DWORD w;SYSTEMTIME st;
 if(logh==INVALID_HANDLE_VALUE)return;
 GetLocalTime(&st);t[0]=0;wdec2(t,st.wHour);wcat(t,L":");wdec2(t,st.wMinute);wcat(t,L":");wdec2(t,st.wSecond);
 wcat(t,L" [");wdec(t,GetTickCount());wcat(t,L"] ");
 WriteFile(logh,t,wlen(t)*2,&w,0);WriteFile(logh,s,wlen(s)*2,&w,0);WriteFile(logh,L"\r\n",4,&w,0);FlushFileBuffers(logh);
}

#if NAV_MODE==1
/* ================================ launcher ================================ */
#define LISA_MSG 0x8321
#define NAV_MSG 0x806C
#define CMD_EXEC_SUCCESS 0x1F
#define CMD_READY_TO_DIE 0x24
#define CMD_SCREEN_CHANGED 0x27
#define SCREEN_ID 1
static HWND navw;static BOOL nav_on,camera,call,exec_sent,win_shown,menu;static DWORD start_tick;
static DWORD seen_hint,hint_on,hint_t;static NAVCTL*ctl;static NAVCTL ctl_dummy;static NAVCTL*cp;static NAVCTL cp_dummy;static HANDLE cp_service;static BOOL cp_tried,cp_was;static DWORD cp_seen[3],cp_last[3];static HANDLE service;static DWORD seen_player,seen_service,last_state=99,last_detail,last_player;
/* Music player (HyundaiMuzyka.exe, branch muzyka): from the menu, shown instead of the phone's picture. */
static MUZCTL*mz;static MUZCTL mz_dummy;static BOOL music;static DWORD seen_mhide,seen_mmenu,seen_msnd;
enum {P_HOME,P_SND,P_SET,P_LOOK,P_JAS,P_ADV};static int page;static DWORD page_t;                  /* which of our screens; menu = the phone's picture is put away */
HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const WCHAR*);void*MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
static void note(const WCHAR*s){log_line(s);}
static void note_msg(const WCHAR*what,DWORD msg,DWORD wp,DWORD lp){
 WCHAR s[128];s[0]=0;wcat(s,what);wcat(s,L" msg=");whex(s,msg);wcat(s,L" wParam=");whex(s,wp);wcat(s,L" lParam=");whex(s,lp);note(s);
}
static HWND lisa(void){return FindWindowW(L"LISA",0);}
static BOOL to_lisa(DWORD cmd,DWORD lp){
 HWND l=lisa();BOOL ok=l?PostMessageW(l,LISA_MSG,cmd,lp):FALSE;
 WCHAR s[96];s[0]=0;wcat(s,L"-> LISA 0x8321 cmd=");whex(s,cmd);wcat(s,L" lParam=");whex(s,lp);wcat(s,ok?L" ok":L" FAILED (no LISA window)");note(s);
 return ok;
}
/* "Hide": Lisa still takes the navigation for the screen in front, so its own buttons do not answer (user report
 * 2026-12-20). It is told to show the screen of the source that plays now, as the factory test tool Barney does:
 * 0x8064, (0x1B << 16) | 0x73, source -> ChangeToActiveAudio(source, screen) (analysis\ZRODLO.md, way B, car 2026-12-17).
 * Source = byte 0 of Lisa's StatusBarSharedMemory (0 FM ... 6 AUX). Unreadable or unknown: nothing is sent. */
static void lisa_screen(void){
 static const volatile BYTE*sb;HWND l=lisa();DWORD s;BOOL ok;WCHAR m[80];
 if(!sb){HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,0,L"StatusBarSharedMemory");if(h){sb=(const volatile BYTE*)MapViewOfFile(h,4,0,0,0);if(!sb)CloseHandle(h);}}
 s=sb?sb[0]:99;
 if(!l||s>6){m[0]=0;wcat(m,L"Hide: radio screen not asked (");wcat(m,l?L"source ":L"no LISA, source ");wdec(m,s);wcat(m,L")");note(m);return;}
 ok=PostMessageW(l,0x8064,(0x1BUL<<16)|0x73UL,(LPARAM)s);
 m[0]=0;wcat(m,L"Hide: LISA asked for the screen of source ");wdec(m,s);wcat(m,ok?L" ok":L" FAILED");note(m);
}
/* The one place that decides what is on the screen. The picture first when it has to go (the player hides itself
 * within 10 ms), our window underneath carries the menu / status text. */
/* TRUE = an iPhone is connected (or its session just ended) and no Android phone is in use. */
static BOOL cp_on(void){return cp->state>=CAR_PREPARE&&cp->state<=CAR_REPLUG&&!(ctl->state>=CAR_PREPARE&&ctl->state<=CAR_LIVE);}
static void apply(void){
 BOOL win=nav_on&&!camera&&!call,pic=win&&!menu&&!hint_on&&!music,mus=win&&!menu&&music;NAVCTL*now=cp_on()?cp:ctl,*other=now==cp?ctl:cp;
 other->want_visible=0;if(!pic)now->want_visible=0;
 if(!mus)mz->want_visible=0;
 if(win!=win_shown){win_shown=win;ShowWindow(navw,win?5:0);if(win)SetForegroundWindow(navw);}
 if(win)InvalidateRect(navw,0,TRUE);
 if(pic)now->want_visible=1;
 if(mus)mz->want_visible=1;
}
static BOOL service_alive(void){return service&&WaitForSingleObject(service,0)!=0;}
/* Newest \Storage Card\Hyundai1xx folder with the car-mode service (CAR.txt next to HyundaiDiag103.exe). */
static BOOL find_aa(WCHAR*out){
 WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW(L"\\Storage Card\\Hyundai1*",&f);WCHAR best[MAX_PATH],p[MAX_PATH];BOOL any=FALSE;
 if(h==INVALID_HANDLE_VALUE)return FALSE;
 do{if(!(f.dwFileAttributes&0x10)||wlen(f.cFileName)!=10)continue;
  p[0]=0;wcat(p,L"\\Storage Card\\");wcat(p,f.cFileName);wcat(p,L"\\CAR.txt");
  if(GetFileAttributesW(p)==0xffffffffUL)continue;
  if(!any||f.cFileName[7]>best[7]||(f.cFileName[7]==best[7]&&(f.cFileName[8]>best[8]||(f.cFileName[8]==best[8]&&f.cFileName[9]>best[9])))){wcpy(best,f.cFileName);any=TRUE;}
 }while(FindNextFileW(h,&f));
 FindClose(h);
 if(any){out[0]=0;wcat(out,L"\\Storage Card\\");wcat(out,best);wcat(out,L"\\HyundaiDiag103.exe");}
 return any;
}
static DWORD run_err;                                /* why Windows did not start the service (photo from the car 2026-12-26: only "error" on the screen) */
static void start_service(void){
 WCHAR p[MAX_PATH],s[MAX_PATH+40],cl[8];PROCESS_INFORMATION pi;BOOL ok;
 if(service)return;                                  /* once per radio start: its driver stays loaded */
 if(!find_aa(p)){note(L"Android Auto: no \\Storage Card\\Hyundai1xx with CAR.txt");ctl->state=CAR_ERROR;ctl->detail=90;return;}
 ctl->state=CAR_LOADING;ctl->detail=0;wcpy(cl,L"car");
 ok=CreateProcessW(p,cl,0,0,FALSE,0,0,0,0,&pi);run_err=ok?0:GetLastError();
 s[0]=0;wcat(s,L"Android Auto service: ");wcat(s,p);wcat(s,ok?L" ok":L" FAILED, error ");if(!ok)wdec(s,run_err);note(s);
 if(ok){CloseHandle(pi.thread);service=pi.process;}else{ctl->state=CAR_ERROR;ctl->detail=91;}
}
/* CarPlay is optional: started once, when its folder is there and the Android Auto driver is armed (or can not be). */
static const WCHAR CP_EXE[]=L"\\Storage Card\\HyundaiCP\\HyundaiCarPlay.exe",CP_MARK[]=L"\\Storage Card\\HyundaiCP\\CARPLAY.txt";
static void start_carplay(void){
 WCHAR cl[8],s[60];PROCESS_INFORMATION pi;BOOL ok;
 if(cp_tried||ctl->state<CAR_WAIT_PHONE||ctl->state==CAR_REPLUG)return;
 cp_tried=TRUE;if(GetFileAttributesW(CP_MARK)==0xffffffffUL){note(L"CarPlay: not installed");return;}
 cp->state=CAR_LOADING;cp->detail=0;wcpy(cl,L"car");ok=CreateProcessW(CP_EXE,cl,0,0,FALSE,0,0,0,0,&pi);
 s[0]=0;if(!ok){wcat(s,L"CarPlay service: FAILED, error ");wdec(s,GetLastError());}note(ok?L"CarPlay service: started":s);if(ok){CloseHandle(pi.thread);cp_service=pi.process;}else{cp->state=CAR_ERROR;cp->detail=91;}
}
#include "nav_snd.h"
static void nav_show(void){
 page=P_HOME;music=FALSE;nav_on=TRUE;menu=FALSE;hint_on=0;start_service();
 if(ctl->state==CAR_ENDED)ctl->cmd_start++;          /* ended from the menu earlier: connect again */
 if(cp->state==CAR_ENDED||cp->state==CAR_REPLUG)cp->cmd_start++;
 apply();to_lisa(CMD_SCREEN_CHANGED,SCREEN_ID);
}
#include "nav_voice.h"
static void go_out(void){
 PROCESS_INFORMATION pi;BOOL ok;HWND l;
 if(MessageBoxW(navw,TR(L"Przejsc do Windows CE?\r\nRadio (Lisa) zostanie zamkniete do restartu radia.",L"Go to Windows CE?\r\nThe radio program will be closed until the radio is restarted."),L"HyundaiNav",MB_YESNO)!=IDYES){note(L"Go out: cancelled");return;}
 ctl->cmd_end++;cp->cmd_end++;
 ok=CreateProcessW(L"\\Windows\\explorer.exe",0,0,0,FALSE,0,0,0,0,&pi);if(ok){CloseHandle(pi.thread);CloseHandle(pi.process);}
 note(ok?L"Go out: explorer started":L"Go out: explorer FAILED");
 l=lisa();
 note(l&&PostMessageW(l,0x8064,(7UL<<16)|0x700AUL,0)?L"Go out: LISA close-all posted (as Snowball)":L"Go out: LISA close-all FAILED");
 nav_on=FALSE;apply();
}
#define NAV_VERSION L"0.8"                                        /* the package, shown in the settings; package.ps1 checks it */
/* Sound mode, kept in a small file: the file exists = B. */
static const WCHAR SND_FILE[]=L"\\Storage Card\\HyundaiNav\\dzwiek_B.txt";
static void sound_switch(void){
 HANDLE h;cp->audio_mode=ctl->audio_mode=!ctl->audio_mode;
 if(ctl->audio_mode){h=CreateFileW(SND_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(SND_FILE);
 note(ctl->audio_mode?L"Sound mode B":L"Sound mode A");InvalidateRect(navw,0,TRUE);
}
/* "Time from the phone": off unless turned on here, the file exists = on. */
static const WCHAR CLK_FILE[]=L"\\Storage Card\\HyundaiNav\\zegar_z_telefonu.txt";
static void clock_switch(void){
 HANDLE h;cp->clock_mode=ctl->clock_mode=!ctl->clock_mode;
 if(ctl->clock_mode){h=CreateFileW(CLK_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(CLK_FILE);
 note(ctl->clock_mode?L"Clock from the phone: on":L"Clock from the phone: off");InvalidateRect(navw,0,TRUE);
}
/* 30 pictures a second are smoother on this radio (test 2026-12-14); the file exists = 60, chosen under "Advanced". The running session is started
 * anew by the service. Since a test version a new file name: choices made while both were in the main settings are forgotten, everybody starts with the smooth ones. */
static const WCHAR FPS_FILE[]=L"\\Storage Card\\HyundaiNav\\aa_60.txt";
static void fps_switch(void){
 HANDLE h;ctl->video_30=!ctl->video_30;
 if(!ctl->video_30){h=CreateFileW(FPS_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}else DeleteFileW(FPS_FILE);
 note(ctl->video_30?L"Picture: 30 a second":L"Picture: 60 a second");InvalidateRect(navw,0,TRUE);
}
/* CarPlay picture: 640 = a smaller picture from the phone, enlarged by the graphics unit (much less work for the decoder; the service goes back to 800x480 by
 * itself when the phone does not take it). Usual since a test version: with 800 the picture lags (car 2026-12-28). The file exists = 800, chosen under "Advanced". The
 * third choice of the test versions, drawn without the graphics unit, is gone from the menu; the service still does so by itself when that unit fails its test. */
static const WCHAR BIG_FILE[]=L"\\Storage Card\\HyundaiNav\\carplay_800.txt";
NOINLINE static void small_file(const WCHAR*f,BOOL on){HANDLE h;if(!on){DeleteFileW(f);return;}h=CreateFileW(f,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
static void small_switch(void){
 cp->width=0;cp->picture=!cp->picture;small_file(BIG_FILE,!cp->picture);note(cp->picture?L"CarPlay picture: 640":L"CarPlay picture: 800");InvalidateRect(navw,0,TRUE);
}
static BOOL inr(const RECT*r,LONG x,LONG y){return x>=r->left&&x<r->right&&y>=r->top&&y<r->bottom;}
static const WCHAR*cp_text(void){
 if(cp_service&&WaitForSingleObject(cp_service,0)==0)return TR(L"Program CarPlay zakonczyl sie. Zrestartuj radio.",L"The CarPlay program has ended. Restart the radio.");
 switch(cp->state){
  case CAR_PREPARE:return cp->detail==2?TR(L"Odblokuj iPhone'a.",L"Unlock the iPhone."):cp->detail==1?TR(L"Na iPhonie kliknij Zaufaj i wpisz kod.",L"On the iPhone tap Trust and enter the passcode."):TR(L"iPhone wykryty, przygotowuje polaczenie...",L"iPhone found, preparing the connection...");
  case CAR_CONNECTING:return cp->detail?TR(L"Lacze... Trzymaj iPhone'a odblokowanego.\r\nJesli zapyta o CarPlay, zezwol.",L"Connecting... Keep the iPhone unlocked.\r\nIf it asks about CarPlay, allow it."):TR(L"Lacze z iPhone'em...",L"Connecting to the iPhone...");
  case CAR_LIVE:return menu?TR(L"Polaczony. Dotknij, aby pokazac obraz.",L"Connected. Touch to show the picture."):TR(L"Polaczony, wlaczam obraz...",L"Connected, starting the picture...");
  case CAR_ENDED:return TR(L"CarPlay zakonczony. MAP laczy ponownie.",L"CarPlay ended. MAP connects again.");
  case CAR_RETRY:return TR(L"Polaczenie przerwane, lacze ponownie...",L"Connection lost, connecting again...");
  case CAR_REPLUG:return cp->detail==1?TR(L"iPhone nie zaufal radiu.\r\nOdlacz go, podlacz ponownie i kliknij Zaufaj.",L"The iPhone did not trust the radio.\r\nUnplug it, plug it in again and tap Trust."):TR(L"Nie udalo sie polaczyc.\r\nOdlacz iPhone'a i podlacz ponownie.",L"Could not connect.\r\nUnplug the iPhone and plug it in again.");
 }
 return L"";
}
/* The service did not start at all (91), or it stopped with a code. */
NOINLINE static const WCHAR*error_text(void){
 static WCHAR t[160];BOOL run=ctl->detail==91;t[0]=0;
 wcat(t,run?TR(L"Program Android Auto nie wystartowal, blad ",L"Android Auto did not start, error "):TR(L"Blad Android Auto, kod ",L"Android Auto error, code "));wdec(t,run?run_err:ctl->detail);
 wcat(t,!run?TR(L". Zrestartuj radio.",L". Restart the radio."):cp->state==CAR_WAIT_PHONE?TR(L".\r\niPhone: podlacz, CarPlay dziala.",L".\r\niPhone: connect it, CarPlay works."):TR(L".\r\nZainstaluj paczke jeszcze raz.",L".\r\nInstall the package again."));
 return t;
}
NOINLINE static const WCHAR*status_text(void){
 if(hint_on==3){static WCHAR t[90];t[0]=0;wcat(t,TR(L"Muzyka nie wystartowala, blad ",L"The music player did not start, error "));wdec(t,mus_err);wcat(t,TR(L". Zainstaluj ja jeszcze raz.",L". Install it again."));return t;}
 if(hint_on==2)return TR(L"Radio nie przelaczylo sie na Bluetooth.\r\nW Ustawieniach zmien Dzwiek z telefonu na mono.",L"The radio did not switch to Bluetooth.\r\nIn Settings change Phone sound to mono.");
 if(hint_on)return TR(L"Radio gra teraz co innego.\r\nAby sluchac iPhone'a: Dzwiek, CarPlay.",L"The radio is playing something else.\r\nTo hear the iPhone: Sound, CarPlay.");
 if(cp_on())return cp_text();
 if(cp_tried&&(ctl->state==CAR_WAIT_PHONE||(ctl->state==CAR_ERROR&&ctl->detail==90))){
  if(cp->state==CAR_LOADING)return TR(L"Android: podlacz telefon kablem USB.\r\niPhone: jeszcze chwila, przygotowuje CarPlay...",L"Android: connect the phone with a USB cable.\r\niPhone: one moment, preparing CarPlay...");
  if(cp->state==CAR_WAIT_PHONE)return TR(L"Podlacz telefon kablem USB: Android albo iPhone.\r\nJesli jest juz podlaczony: odlacz i podlacz ponownie.",L"Connect a phone with a USB cable: Android or iPhone.\r\nIf it is connected already: unplug it and plug it in again.");
  if(cp->state==CAR_ERROR)return cp->detail==3?TR(L"Android: podlacz telefon kablem USB.\r\niPhone: to radio nie ma ukladu Apple, CarPlay nie zadziala.",L"Android: connect the phone with a USB cable.\r\niPhone: this radio has no Apple chip, CarPlay can not work."):TR(L"Android: podlacz telefon kablem USB.\r\niPhone: blad CarPlay, zrestartuj radio.",L"Android: connect the phone with a USB cable.\r\niPhone: CarPlay error, restart the radio.");}
 if(service&&!service_alive())return TR(L"Program Android Auto zakonczyl sie. Zrestartuj radio.",L"The Android Auto program has ended. Restart the radio.");
 switch(ctl->state){
  case CAR_LOADING:return TR(L"Uruchamiam Android Auto...",L"Starting Android Auto...");
  case CAR_WAIT_PHONE:return TR(L"Podlacz telefon kablem USB.\r\nJesli jest juz podlaczony: odlacz i podlacz ponownie.",L"Connect the phone with a USB cable.\r\nIf it is connected already: unplug it and plug it in again.");
  case CAR_PREPARE:return TR(L"Telefon wykryty, przygotowuje polaczenie...",L"Phone found, preparing the connection...");
  case CAR_CONNECTING:return ctl->detail?TR(L"Lacze... Jesli to trwa: odblokuj telefon\r\ni pozwol na Android Auto.",L"Connecting... If this takes long: unlock the phone\r\nand allow Android Auto."):TR(L"Lacze z telefonem...",L"Connecting to the phone...");
  case CAR_LIVE:return menu?TR(L"Polaczone. Dotknij, aby pokazac obraz.",L"Connected. Touch to show the picture."):TR(L"Polaczone, wlaczam obraz...",L"Connected, starting the picture...");
  case CAR_ENDED:return TR(L"Zakonczono. Aby polaczyc ponownie:\r\nodlacz telefon i podlacz.",L"Ended. To connect again:\r\nunplug the phone and plug it in.");
  case CAR_RETRY:return TR(L"Polaczenie przerwane, lacze ponownie...",L"Connection lost, connecting again...");
  case CAR_REPLUG:if(ctl->detail==2)return TR(L"Polaczenie przerwane.\r\nOdlacz telefon i podlacz ponownie.",L"Connection lost.\r\nUnplug the phone and plug it in again.");
   return TR(L"Nie udalo sie polaczyc.\r\nOdlacz telefon i podlacz ponownie.",L"Could not connect.\r\nUnplug the phone and plug it in again.");
  case CAR_ERROR:return ctl->detail==1?TR(L"Inny program Android Auto jest juz zaladowany.\r\nZrestartuj radio.",L"Another Android Auto program is already loaded.\r\nRestart the radio."):ctl->detail==90?TR(L"Brak programu Android Auto na karcie radia.\r\nUruchom NavInstall.exe.",L"Android Auto is not on the radio.\r\nRun NavInstall.exe."):error_text();
 }
 return TR(L"Dotknij, aby polaczyc telefon.",L"Touch to connect a phone.");
}
#include "nav_ui.h"
#ifdef NAV_TLO
static void tlo_paint(HDC);static void tlo_tick(void);
#endif
#include "nav_snd_ui.h"
#include "nav_jas.h"
#include "nav_home.h"
NOINLINE static void paint(HWND w){
 PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);DWORD me;
 SetBkMode(dc,1);ui_begin();me=ui_slot(ui_look);
 if(page==P_SND)snd_paint(dc,me);else if(page==P_SET||page==P_ADV)set_paint(dc,me);else if(page==P_JAS)jas_paint(dc,me);else
#ifdef NAV_TLO
 if(page==P_LOOK)tlo_paint(dc);else
#endif
 home_paint(dc,me);
 EndPaint(w,&ps);
}
static WORD clock_min=99;
/* ---- the keys NAV and MAP (Lisa.exe: HK_accumulated_msg_proc, HK_Nav_Proc, HK_Map_Proc, ChangetoNavScreen) ----
 * Lisa sends 3 for NAV and 1 for MAP and then stands still for up to 3 s until the navigation says that its screen is there. Until a test version NAV had no answer at
 * all, MAP none while the picture was already shown: the radio did not react to anything in that time (car 2026-12-27: five times 3.1 s in a row).
 * NAV = our home screen, MAP = the picture of the phone. Lisa also sends 3 by itself when it goes back to "the navigation" (after a call or a message box,
 * before the radio switches off). The last key is at 0x000E4A4C: 9 NAV, 8 MAP; with another one there what is shown stays. The services are started a second
 * later, not when the ignition goes off. */
static DWORD nav_t;
static void nav_key(void){
 DWORD k=9;lisa_read(0x000E4A4CUL,&k);
 if(nav_on&&(camera||(k&255)!=9))apply();
 else{call=FALSE;nav_on=TRUE;hint_on=0;nav_t=GetTickCount()|1;open_page(P_HOME);}
 to_lisa(CMD_SCREEN_CHANGED,SCREEN_ID);
}
NOINLINE static void tick(void){
 if(!exec_sent&&GetTickCount()-start_tick<60000&&lisa())exec_sent=to_lisa(CMD_EXEC_SUCCESS,0);
 if(ctl->menu_player!=seen_player||ctl->menu_service!=seen_service){
  seen_player=ctl->menu_player;seen_service=ctl->menu_service;note(L"Menu requested from the picture / phone");open_page(P_HOME);}
 if(service||ctl->state==CAR_ERROR)start_carplay();
 if(cp->menu_player!=cp_seen[0]||cp->menu_service!=cp_seen[1]){cp_seen[0]=cp->menu_player;cp_seen[1]=cp->menu_service;note(L"Menu requested from CarPlay");open_page(P_HOME);}
 if(cp->state!=cp_last[0]||cp->detail!=cp_last[1]||cp->player!=cp_last[2]||cp_on()!=cp_was){
  WCHAR s[96];cp_last[0]=cp->state;cp_last[1]=cp->detail;cp_last[2]=cp->player;cp_was=cp_on();
  s[0]=0;wcat(s,L"CarPlay state ");wdec(s,cp_last[0]);wcat(s,L" detail ");wdec(s,cp_last[1]);wcat(s,L" player ");wdec(s,cp_last[2]);note(s);apply();}
 if(cp->hint!=cp_seen[2]){cp_seen[2]=cp->hint;note(L"Hint: other audio source (CarPlay)");if(nav_on&&!menu&&!music&&!cp->music_user){hint_on=1;hint_t=GetTickCount();apply();}}
 if(mz->req_hide!=seen_mhide){seen_mhide=mz->req_hide;note(L"Hide (music player)");nav_on=FALSE;apply();lisa_screen();}
 if(mz->req_menu!=seen_mmenu){seen_mmenu=mz->req_menu;note(L"Menu requested from the music player");open_page(P_HOME);}
 if(mz->req_sound!=seen_msnd){seen_msnd=mz->req_sound;note(L"Sound screen requested from the music player");snd_back=TRUE;open_page(P_SND);}
 if(menu&&page==P_HOME&&nav_on&&!phone_on()){menu=FALSE;apply();}                         /* no phone any more: the next one shows its picture by itself */
 {SYSTEMTIME t;GetLocalTime(&t);if(t.wMinute!=clock_min){clock_min=t.wMinute;if(win_shown&&page==P_HOME&&!music&&!ctl->player&&!cp->player)InvalidateRect(navw,0,TRUE);}}
 /* "play" pressed on the Android Auto screen while something else plays: that is what the driver wants to hear */
 if(ctl->hint!=seen_hint){seen_hint=ctl->hint;note(L"Play pressed in Android Auto: its sound is chosen");snd_choose(ctl->music_bt_on?SRC_BT:SRC_AA);}
 snd_tick();jas_tick();ctl->night=jas_night;voice_tick();
 if(nav_t&&(LONG)(GetTickCount()-nav_t)>1000){nav_t=0;if(nav_on)start_service();}
#ifdef NAV_TLO
 tlo_tick();
#endif
 if(hint_on&&GetTickCount()-hint_t>5000){hint_on=0;apply();}
 if(ctl->state!=last_state||ctl->detail!=last_detail||ctl->player!=last_player){
  WCHAR s[96];last_state=ctl->state;last_detail=ctl->detail;last_player=ctl->player;
  s[0]=0;wcat(s,L"Service state ");wdec(s,last_state);wcat(s,L" detail ");wdec(s,last_detail);wcat(s,L" player ");wdec(s,last_player);note(s);
  if(win_shown)InvalidateRect(navw,0,TRUE);}
}
#ifdef NAV_TLO
/* ---- look of the radio's own screens: HyundaiTlo.exe writes the graphics files, seen after a restart ---- */
#include "tloctl.h"
static const WCHAR TLO_EXE[]=L"\\Storage Card\\HyundaiNav\\Tlo\\HyundaiTlo.exe";
static const WCHAR TLO_SEL[]=L"\\Storage Card\\HyundaiNav\\Tlo\\wybor.txt";      /* look in the files, one byte; none = factory */
static const WCHAR TLO_BAD[]=L"\\Storage Card\\HyundaiNav\\Tlo\\zapis.txt";      /* exists while (or after) a write was not finished */
static const RECT b_t[6]={{20,68,266,193},{277,68,523,193},{534,68,780,193},{20,204,266,329},{277,204,523,329},{534,204,780,329}};
static const WCHAR t_id[]=L"ABCDE0";static const WCHAR*const t_name[2][6]={{L"Zachod slonca",L"Zorza",L"Grafit",L"Swieta",L"Terminal",L"Fabryczny"},{L"Sunset",L"Aurora",L"Graphite",L"Christmas",L"Terminal",L"Factory"}};
static TLOCTL*tc;static DWORD tlo_seq;static char tlo_sel='0';
static char get_byte(const WCHAR*p){char c=0;DWORD n=0;HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return 0;if(!ReadFile(h,&c,1,&n,0)||n!=1)c=0;CloseHandle(h);return c;}
static void tlo_open(void){tlo_sel=get_byte(TLO_SEL);if(tlo_sel<'A'||tlo_sel>'E')tlo_sel='0';open_page(P_LOOK);}
static void tlo_choose(DWORD i){
 WCHAR c[2],s[400];PROCESS_INFORMATION pi;BOOL ok;
 s[0]=0;wcat(s,TR(L"Zapisac wyglad: ",L"Write this look: "));wcat(s,t_name[en][i]);
 wcat(s,TR(L"?\r\n\r\nEkrany radia zostana zamkniete, zapis potrwa do minuty.\r\nNIE WYLACZAJ ZAPLONU, az zobaczysz \"Gotowe\".\r\nPotem zrestartuj radio.",L"?\r\n\r\nThe radio screens will close, writing takes up to a minute.\r\nDO NOT SWITCH OFF THE IGNITION until you see \"Done\".\r\nThen restart the radio."));
 if(MessageBoxW(navw,s,TR(L"Wyglad radia",L"Look of the radio"),MB_YESNO)!=IDYES){note(L"Look: cancelled");return;}
 ctl->cmd_end++;cp->cmd_end++;                                     /* as Go Out: the Android Auto session ends */
 c[0]=t_id[i];c[1]=0;ok=CreateProcessW(TLO_EXE,c,0,0,FALSE,0,0,0,0,&pi);if(ok){CloseHandle(pi.thread);CloseHandle(pi.process);}
 note(ok?L"Look: program started":L"Look: program FAILED to start");
 if(!ok)MessageBoxW(navw,TR(L"Brak programu na karcie radia. Uruchom TloInstall.exe.",L"The program is not on the radio. Run TloInstall.exe."),TR(L"Wyglad radia",L"Look of the radio"),0);
}
/* Every button in the colours of its look: body, edge and the bar with the highlight colour. */
static void tlo_paint(HDC dc){
 static const WCHAR*const big[2][6]={{L"Zachod slonca",L"Zorza",L"Grafit",L"Swieta",L"Terminal",L"Fabryczny"},{L"Sunset",L"Aurora",L"Graphite",L"Christmas",L"Terminal",L"Factory"}};
 static const WCHAR*const sub[2][6]={{L"fiolet i pomarancz",L"turkusowe przyciski",L"pomaranczowy akcent",L"czerwien i zloto",L"zielony ekran",L"oryginalne grafiki"},{L"purple and orange",L"turquoise buttons",L"orange accent",L"red and gold",L"green screen",L"original graphics"}};
 DWORD i;RECT r;BOOL bad=GetFileAttributesW(TLO_BAD)!=0xffffffffUL;
 for(i=0;i<6;i++){BOOL now=(char)t_id[i]==tlo_sel;ui_tile(&b_t[i],i,now,now?5:2);
  if(now){r=b_t[i];r.left+=5;r.right-=5;r.top+=5;r.bottom-=5;ui_tile(&r,i,0,0);}
  r=b_t[i];r.left+=20;r.right-=20;r.top+=82;r.bottom-=14;ui_tile(&r,i,1,0);}
 page_tiles(ui_slot(ui_look));ui_show(dc);page_head(dc,TR(L"Wyglad ekranow radia",L"Look of the radio screens"));
 for(i=0;i<6;i++){r=b_t[i];ui_text(dc,r.left,r.top+11,r.right,r.top+45,big[en][i],0,FALSE,0x25);ui_text(dc,r.left,r.top+48,r.right,r.top+72,sub[en][i],2,FALSE,0x25);
  if((char)t_id[i]==tlo_sel)ui_text(dc,r.left,r.top+82,r.right,r.bottom-14,TR(L"wybrany",L"chosen"),2,TRUE,0x25);}
 ui_text(dc,20,362,780,440,bad?TR(L"UWAGA: ostatni zapis zostal przerwany.\r\nWybierz wyglad jeszcze raz albo Fabryczny.",L"WARNING: the last write was interrupted.\r\nChoose a look again, or Factory."):TR(L"Zmiana wymaga restartu radia.\r\nOryginalne grafiki zostaja w kopii: Fabryczny przywraca je w calosci.",L"A change needs a restart of the radio.\r\nThe original graphics are kept in a copy: Factory restores all of them."),2,FALSE,0x11);
}
static void tlo_click(LONG x,LONG y){DWORD i;for(i=0;i<6;i++)if(inr(&b_t[i],x,y)){tlo_choose(i);break;}}
static void tlo_tick(void){
 WCHAR s[140];DWORD i;
 if(!tc||tc->seq==tlo_seq)return;
 tlo_seq=tc->seq;s[0]=0;wcat(s,L"Tlo ");for(i=0;i<111&&tc->msg[i];i++)s[4+i]=tc->msg[i];
 s[4+i]=0;note(s);
}
#endif
static LRESULT nav_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==NAV_MSG){
  switch(wp){                                      /* the screen first, the log (flash) after */
   case 0x48:case 1:jas_awake();call=FALSE;if(!nav_on||menu||music||(wp==0x48&&(cp_on()?cp->state==CAR_ENDED||cp->state==CAR_REPLUG:ctl->state==CAR_ENDED)))nav_show();else{apply();to_lisa(CMD_SCREEN_CHANGED,SCREEN_ID);}break;
   case 3:jas_awake();nav_key();break;
   case 0x0A:case 0x0B:case 0x2E:jas_msg(wp);if(GetTickCount()-jas_sent<1000)return 0;break;      /* the echo of our own word: not into the log */
   case 2:nav_on=FALSE;apply();break;
   case 0x35:camera=lp!=0;apply();break;
   case 0x30:call=lp!=0;apply();break;
   case 0x29:nav_on=FALSE;apply();break;
   case 0x2B:nav_on=FALSE;apply();break;
   case 0x0E:jas_off=1;nav_on=FALSE;apply();note_msg(L"<- LISA",msg,wp,(DWORD)lp);to_lisa(CMD_READY_TO_DIE,0);return 1;
  }
  note_msg(L"<- LISA",msg,wp,(DWORD)lp);return 0;
 }
 if(msg==0x4a){                                   /* WM_COPYDATA */
  const COPYDATASTRUCT*c=(const COPYDATASTRUCT*)lp;WCHAR s[160];DWORD i;
  s[0]=0;wcat(s,L"<- WM_COPYDATA from=");whex(s,wp);
  if(c){wcat(s,L" dwData=");whex(s,c->dwData);wcat(s,L" bytes=");wdec(s,c->cbData);wcat(s,L" :");
   for(i=0;c->lpData&&i<c->cbData&&i<16;i++){WCHAR h[4];static const WCHAR x[]=L"0123456789ABCDEF";h[0]=L' ';h[1]=x[c->lpData[i]>>4];h[2]=x[c->lpData[i]&15];h[3]=0;wcat(s,h);}}
  note(s);return 1;
 }
 if(msg==WM_TIMER){tick();return 0;}
 if(msg==WM_PAINT){paint(w);return 0;}
 if((msg==WM_LBUTTONUP||msg==WM_LBUTTONDOWN||msg==WM_MOUSEMOVE)&&win_shown){
  LONG x=(short)(lp&0xffff),y=(short)((DWORD)lp>>16);
  if(msg!=WM_LBUTTONUP){if(page==P_JAS){if(msg==WM_LBUTTONDOWN)jas_down(x,y);else if(jas_drag)jas_finger(x);}return 0;}
  if(jas_drag){jas_up(x,y);return 0;}
  if(page==P_HOME){home_click(x,y);return 0;}
  if(inr(&p_back,x,y)){if(page==P_SND&&snd_back)music_show();else open_page(page==P_LOOK||page==P_JAS||page==P_ADV?P_SET:P_HOME);return 0;}
  if(page==P_SND)snd_click(x,y);else if(page==P_JAS)jas_up(x,y);
#ifdef NAV_TLO
  else if(page==P_LOOK)tlo_click(x,y);
#endif
  else set_click(x,y);
  return 0;
 }
 if(msg==WM_DESTROY){nav_on=FALSE;apply();PostQuitMessage(0);return 0;}
 if(msg>=0x400&&msg!=NAV_MSG)note_msg(L"<- other",msg,wp,(DWORD)lp);
 return DefWindowProcW(w,msg,wp,lp);
}
void WINAPI DiagEntry(void){
 WNDCLASS wc;MSG m;const WCHAR*cl=GetCommandLineW();WCHAR s[300];HANDLE h;
 if(FindWindowW(L"LGENavi",0)){ExitProcess(0);return;}
 CreateDirectoryW(OWN_DIR,0);
 {WCHAR p[MAX_PATH];p[0]=0;wcat(p,OWN_DIR);wcat(p,L"\\nav_log.txt");log_open(p,TRUE);}
 s[0]=0;wcat(s,L"=== HyundaiNav stage 4 start (");wcat(s,nav_marker);wcat(s,L"), command line: ");if(cl&&wlen(cl)<200)wcat(s,cl);log_line(s);
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(NAVCTL),NAVCTL_NAME);ctl=h?(NAVCTL*)MapViewOfFile(h,2,0,0,0):0;
 if(!ctl){ctl=&ctl_dummy;log_line(L"Shared memory failed");}
 if(ctl->magic!=NAVCTL_MAGIC)ctl->magic=NAVCTL_MAGIC;
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(NAVCTL),L"HyundaiCpCtl1");cp=h?(NAVCTL*)MapViewOfFile(h,2,0,0,0):0;if(!cp)cp=&cp_dummy;
 if(cp->magic!=NAVCTL_MAGIC)cp->magic=NAVCTL_MAGIC;
 cp->want_visible=0;cp_seen[0]=cp->menu_player;cp_seen[1]=cp->menu_service;cp_seen[2]=cp->hint;
 ctl->music_bt=GetFileAttributesW(MBT_FILE)!=0xffffffffUL;ctl->audio_mode=GetFileAttributesW(SND_FILE)!=0xffffffffUL;ctl->clock_mode=GetFileAttributesW(CLK_FILE)!=0xffffffffUL;ctl->video_30=GetFileAttributesW(FPS_FILE)==0xffffffffUL;en=GetFileAttributesW(EN_FILE)!=0xffffffffUL;
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(MUZCTL),MUZCTL_NAME);mz=h?(MUZCTL*)MapViewOfFile(h,2,0,0,0):0;if(!mz)mz=&mz_dummy;
 if(mz->magic!=MUZCTL_MAGIC)mz->magic=MUZCTL_MAGIC;
 mz->want_visible=0;seen_mhide=mz->req_hide;seen_mmenu=mz->req_menu;seen_msnd=mz->req_sound;snd_start();jas_start();
 cp->clock_mode=ctl->clock_mode;cp->audio_mode=ctl->audio_mode;cp->picture=GetFileAttributesW(BIG_FILE)==0xffffffffUL;ctl->want_visible=0;seen_player=ctl->menu_player;seen_service=ctl->menu_service;seen_hint=ctl->hint;
#ifdef NAV_TLO
 {HANDLE t=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(TLOCTL),TLOCTL_NAME);tc=t?(TLOCTL*)MapViewOfFile(t,2,0,0,0):0;if(tc)tlo_seq=tc->seq;}
#endif
 start_tick=GetTickCount();
 memset(&wc,0,sizeof(wc));wc.proc=nav_proc;wc.instance=GetModuleHandleW(0);wc.name=L"LGENavi";
 if(!RegisterClassW(&wc)){log_line(L"RegisterClass failed");ExitProcess(1);return;}
 navw=CreateWindowExW(0,L"LGENavi",L"LGENavi",WS_POPUP,0,0,800,480,0,0,wc.instance,0);
 if(!navw){log_line(L"CreateWindow failed");ExitProcess(1);return;}
 exec_sent=to_lisa(CMD_EXEC_SUCCESS,0);
 SetTimer(navw,1,100,0);
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 log_line(L"=== HyundaiNav end");
 ExitProcess(0);
}

#else
/* ========================= installer / restore ========================= */
static WCHAR rep[8192];static const WCHAR*partly;                  /* done, but this part of it is missing: said in the last line too */
static void radd(const WCHAR*s){if(wlen(rep)+wlen(s)<COUNT(rep)-2)wcat(rep,s);}
static void rline(const WCHAR*s){radd(s);radd(L"\r\n");log_line(s);}
static void sibling(WCHAR*out,const WCHAR*name){DWORD i,k=0;GetModuleFileNameW(0,out,MAX_PATH);for(i=0;out[i];i++)if(out[i]==L'\\')k=i+1;out[k]=0;wcat(out,name);}
static BOOL exists(const WCHAR*p){return GetFileAttributesW(p)!=0xffffffffUL;}
/* TRUE when the file contains our marker (UTF-16) - i.e. it is the launcher, never the original. */
static BOOL has_mark(const WCHAR*p,const WCHAR*mark,DWORD ml){
 static BYTE buf[262144];HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n=0,i,k;BOOL hit=FALSE;
 if(h==INVALID_HANDLE_VALUE)return FALSE;
 if(GetFileSize(h,0)<=sizeof(buf)&&ReadFile(h,buf,sizeof(buf),&n,0))
  for(i=0;i+ml<=n&&!hit;i++){for(k=0;k<ml&&buf[i+k]==((const BYTE*)mark)[k];k++);if(k==ml)hit=TRUE;}
 CloseHandle(h);return hit;
}
static BOOL is_ours(const WCHAR*p){return has_mark(p,nav_marker,(wlen(nav_marker)-1)*2);}   /* any stage */
static BOOL same_file(const WCHAR*a,const WCHAR*b){
 static BYTE x[32768],y[32768];HANDLE ha=CreateFileW(a,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0),hb;DWORD na,nb,i;BOOL ok=FALSE;
 if(ha==INVALID_HANDLE_VALUE)return FALSE;
 hb=CreateFileW(b,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(hb!=INVALID_HANDLE_VALUE){
  if(GetFileSize(ha,0)==GetFileSize(hb,0))for(;;){
   na=nb=0;if(!ReadFile(ha,x,sizeof(x),&na,0)||!ReadFile(hb,y,sizeof(y),&nb,0)||na!=nb)break;
   if(!na){ok=TRUE;break;}
   for(i=0;i<na&&x[i]==y[i];i++);
   if(i<na)break;
  }
  CloseHandle(hb);
 }
 CloseHandle(ha);return ok;
}
/* Out of Windows' memory onto the card now: the radio is restarted right after an installation. */
static void flushed(const WCHAR*p){HANDLE h=CreateFileW(p,GENERIC_WRITE,0,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE){FlushFileBuffers(h);CloseHandle(h);}}
/* The launcher is written next to the old one and checked before the old one goes: a power cut leaves the old file, the new file
 * or none (NavInstall / NavRestore repair that), never half a file. */
static BOOL put_launcher(const WCHAR*src){
 static const WCHAR tmp[]=L"\\Storage Card\\LGENavi\\eXpedi_CE.new";
 DeleteFileW(tmp);if(!CopyFileW(src,tmp,FALSE)||!same_file(src,tmp)){DeleteFileW(tmp);return FALSE;}
 if(exists(NAV_EXE)&&!DeleteFileW(NAV_EXE)){DeleteFileW(tmp);return FALSE;}
 if(!MoveFileW(tmp,NAV_EXE)){CopyFileW(tmp,NAV_EXE,FALSE);DeleteFileW(tmp);}
 flushed(NAV_EXE);return same_file(src,NAV_EXE);
}
DWORD GetWindowThreadProcessId(HWND,DWORD*);HANDLE OpenProcess(DWORD,BOOL,DWORD);void Sleep(DWORD);
/* The navigation (original or launcher) may still run after Go Out: on a yes, WM_CLOSE, wait up to 5 s,
 * then end the process. TRUE = no navigation window any more. */
static BOOL close_nav(const WCHAR*title){
 HWND n=FindWindowW(L"LGENavi",0);DWORD i,pid=0;HANDLE h;
 if(!n)return TRUE;
 if(MessageBoxW(0,TR(L"Nawigacja (LGENavi) jeszcze dziala.\r\nZamknac ja teraz? (wroci po restarcie radia)",L"The navigation (LGENavi) is still running.\r\nClose it now? (it comes back after a restart)"),title,MB_YESNO)!=IDYES){rline(L"Navigation running, user chose not to close it");return FALSE;}
 PostMessageW(n,0x10,0,0);
 for(i=0;i<50&&FindWindowW(L"LGENavi",0);i++)Sleep(100);
 if(!FindWindowW(L"LGENavi",0)){rline(L"Navigation closed (WM_CLOSE)");return TRUE;}
 GetWindowThreadProcessId(n,&pid);h=pid?OpenProcess(0,FALSE,pid):0;
 if(h){TerminateProcess(h,0);CloseHandle(h);}
 for(i=0;i<30&&FindWindowW(L"LGENavi",0);i++)Sleep(100);
 rline(FindWindowW(L"LGENavi",0)?L"Navigation could NOT be closed":L"Navigation process ended");
 return !FindWindowW(L"LGENavi",0);
}
#if NAV_MODE==4
/* Trial backgrounds: files to \Storage Card\HyundaiNav\Tlo and the launcher with the "Tlo" button over ours. */
BOOL GetExitCodeProcess(HANDLE,DWORD*);
/* The full original of the graphics (from the radio, never from the package) on the radio and in the main folder of the stick,
 * outside AndroidAuto, which Przygotuj.bat replaces. Made by HyundaiTlo.exe. */
static void tlo_copies(void){
 WCHAR exe[MAX_PATH],a[MAX_PATH],s[120];DWORD i,n,code=99;PROCESS_INFORMATION pi;
 GetModuleFileNameW(0,a,MAX_PATH);for(i=1;a[i]&&a[i]!=L'\\';i++);
 a[i]=0;exe[0]=L'K';exe[1]=0;if(!weq(a,L"\\Storage Card")){wcat(exe,a);wcat(exe,L"\\KopiaGrafikRadia\\oryginal.bin");}
 rline(TR(L"Kopia oryginalnych grafik: to moze potrwac kilka minut.",L"Copy of the original graphics: this may take a few minutes."));
 a[0]=0;wcat(a,OWN_DIR);wcat(a,L"\\Tlo\\HyundaiTlo.exe");
 if(CreateProcessW(a,exe,0,0,FALSE,0,0,0,0,&pi)){
  for(n=0;n<1200&&WaitForSingleObject(pi.process,500)!=0;n++);                   /* at most 10 minutes */
  if(n==1200)code=98;else GetExitCodeProcess(pi.process,&code);
  CloseHandle(pi.thread);CloseHandle(pi.process);}
 if(code==0)rline(exe[1]?L"Full copy of the original graphics: on the radio and on the stick (folder KopiaGrafikRadia, keep it).":L"Full copy of the original graphics: on the radio.");
 else if(code==60)rline(L"This radio uses other graphics (e.g. Kia): its screens are not changed, no copy needed.");
 else if(code==61)rline(L"Full copy of the original graphics: on the radio. NOT on the stick (no room or write-protected).");
 else{s[0]=0;wcat(s,L"NO full copy of the original graphics, code ");wdec(s,code);rline(s);rline(L"17 = no room, 18 = the radio's graphics are not the originals. A look can not be chosen without the copy.");}
}
static BOOL tlo_install(void){
 static const WCHAR*const need[]={L"A_98.bmp",L"A_62.bmp",L"A_b13.bmp",L"B_98.bmp",L"B_62.bmp",L"B_b13.bmp",L"C_98.bmp",L"C_62.bmp",L"C_b13.bmp",L"D_98.bmp",L"D_62.bmp",L"D_b13.bmp",L"E_98.bmp",L"E_62.bmp",L"E_b13.bmp",L"A.lut",L"B.lut",L"C.lut",L"D.lut",L"E.lut",L"HyundaiTlo.exe"};
 static const WCHAR*const old[]={L"A_256.bmp",L"A_b256.bmp",L"B_256.bmp",L"B_b256.bmp",L"C_256.bmp",L"C_b256.bmp",L"D_256.bmp",L"D_b256.bmp",L"start.txt"};
 WCHAR a[MAX_PATH],b[MAX_PATH],keep[MAX_PATH],s[MAX_PATH+60];DWORD n;
 sibling(a,L"HyundaiNav.exe");if(!is_ours(a)){rline(L"HyundaiNav.exe next to this program is missing or not the launcher");return FALSE;}
 if(!exists(NAV_ORIG)||!is_ours(NAV_EXE)){rline(L"Run AndroidAuto\\NavInstall.exe first (the launcher is not installed)");rline(L"Najpierw uruchom AndroidAuto\\NavInstall.exe.");return FALSE;}
 {HWND w=FindWindowW(L"HyundaiTlo",0);DWORD pid=0;HANDLE h;                /* the resident program of an earlier version */
  if(w){GetWindowThreadProcessId(w,&pid);PostMessageW(w,0x10,0,0);for(n=0;n<30&&FindWindowW(L"HyundaiTlo",0);n++)Sleep(100);
   if(FindWindowW(L"HyundaiTlo",0)&&pid&&(h=OpenProcess(0,FALSE,pid))!=0){TerminateProcess(h,0);CloseHandle(h);}
   Sleep(300);rline(L"Running background program closed");}}
 CreateDirectoryW(OWN_DIR,0);b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo");CreateDirectoryW(b,0);
 for(n=0;n<COUNT(need);n++){
  sibling(a,L"Tlo\\");wcat(a,need[n]);b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\");wcat(b,need[n]);
  if(same_file(a,b))continue;
  if(!CopyFileW(a,b,FALSE)||!same_file(a,b)){s[0]=0;wcat(s,L"Copy FAILED: ");wcat(s,b);rline(s);return FALSE;}
 }
 keep[0]=0;wcat(keep,OWN_DIR);wcat(keep,L"\\launcher_bez_tla.exe");sibling(a,L"HyundaiNav.exe");
 if(!same_file(a,NAV_EXE)&&(!CopyFileW(NAV_EXE,keep,FALSE)||!same_file(NAV_EXE,keep))){rline(L"Could not keep a copy of the launcher - nothing changed");return FALSE;}
 if(!same_file(a,NAV_EXE)&&!put_launcher(a)){
  rline(L"Copy of the launcher FAILED");rline(same_file(keep,NAV_EXE)||put_launcher(keep)?L"Previous launcher put back":L"Run AndroidAuto\\NavInstall.exe again");return FALSE;}
 for(n=0;n<COUNT(old);n++){b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\");wcat(b,old[n]);DeleteFileW(b);}
 /* a remembered choice of version 2 (in memory only) is not a look in the files */
 b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\org.bin");if(!exists(b)){b[0]=0;wcat(b,OWN_DIR);wcat(b,L"\\Tlo\\wybor.txt");DeleteFileW(b);}
 rline(L"Looks copied, launcher with the Tlo button installed and verified.");
 rline(L"The look itself is chosen on the radio: MAP, Menu, Tlo (Fabryczny = the original graphics).");tlo_copies();return TRUE;
}
#endif
#if NAV_MODE==3||NAV_MODE==5||NAV_MODE==7||NAV_MODE==9
BOOL RemoveDirectoryW(const WCHAR*);
#include "mapy.h"
#endif
#if NAV_MODE==2||NAV_MODE==5||NAV_MODE==8
/* Tested decoder files: size, CRC-32, FNV-1a. */
#define DECODER_0 1074176UL,0x4c5f1a88UL,0xe164ae60UL
#define DECODER_1 132096UL,0xd6857f82UL,0x896f08a7UL
#if NAV_MODE==5||NAV_MODE==8
#define ROM_SAY log_line      /* the box must fit on the screen */
#else
#define ROM_SAY rline
#endif
#include "cerom.h"
#endif
#if NAV_MODE==5||NAV_MODE==6||NAV_MODE==8||NAV_MODE==9
/* CarPlay next to Android Auto: its folder on the radio's card and a launcher that knows it. Android Auto files are not touched. */
static const WCHAR CP_DIR[]=L"\\Storage Card\\HyundaiCP",CP_KEEP[]=L"\\Storage Card\\HyundaiNav\\launcher_bez_carplay.exe";
static const WCHAR*const cp_files[]={L"CARPLAY.txt",L"HyundaiCarPlay.exe",L"HyundaiCPVideo.exe",L"HyundaiCPLink.dll",L"FFMPEG_LICENCJA.txt"};      /* the mark is copied last and removed first */
/* Until a test version a separate 4.1 MB library: user libraries share one address space in Windows CE 6, and it pushed Android Auto's decoder (fixed
 * address, no relocations) off its place = black picture. Now a part of HyundaiCarPlay.exe; the old file goes away. */
#define CP_OLD L"HyundaiCPTls.dll"
/* The choice of the CarPlay picture stays after an installation (640 works in the car, 2026-12-26); removal clears it. */
static void cp_choice(void){DeleteFileW(L"\\Storage Card\\HyundaiNav\\carplay_800.txt");DeleteFileW(L"\\Storage Card\\HyundaiNav\\carplay_640.txt");DeleteFileW(L"\\Storage Card\\HyundaiNav\\carplay_zwykly.txt");}
/* The other two parts that follow the sound screen: the music player and the Android Auto service. */
#define AA_DIR L"\\Storage Card\\Hyundai148"
#define AA_KEEP AA_DIR L"\\HyundaiDiag103.przed_carplay"
#define AA_NEW AA_DIR L"\\dodane_przez_carplay.txt"
static void join(WCHAR*o,const WCHAR*d,const WCHAR*n){o[0]=0;wcat(o,d);wcat(o,L"\\");wcat(o,n);}
/* As the launcher: next to the old file, compared, only then in its place. A file in use or a full card leaves the old one whole. */
static BOOL copy_ok(const WCHAR*a,const WCHAR*b){
 WCHAR t[MAX_PATH];if(same_file(a,b))return TRUE;
 t[0]=0;wcat(t,b);wcat(t,L".new");DeleteFileW(t);
 if(!CopyFileW(a,t,FALSE)||!same_file(a,t)||(exists(b)&&!DeleteFileW(b))){DeleteFileW(t);return FALSE;}
 if(!MoveFileW(t,b)){CopyFileW(t,b,FALSE);DeleteFileW(t);}
 flushed(b);return same_file(a,b);
}
static void cp_path(WCHAR*o,const WCHAR*n){o[0]=0;wcat(o,CP_DIR);wcat(o,L"\\");wcat(o,n);}
#endif
#if NAV_MODE==5||NAV_MODE==8||NAV_MODE==9
/* ---- is the package on the stick whole? ----
 * 2026-12-26, photo of a test version in the car: the screen of a radio that can not start either service. The installer compared the radio with the stick, but
 * nobody checked the stick: in the emulator a service cut short or filled with zeros (stick pulled out of the phone too early) was installed with
 * "RESULT: OK" and gave that screen. SUMY.txt: name of the package, then CRC-32,
 * size and name of every file, then KONIEC, their number and the CRC-32 of the text above. */
static WCHAR pkg_name[12];
static DWORD crc_add(DWORD c,const BYTE*p,DWORD n){static DWORD t[256];DWORD i,k,v;if(!t[1])for(i=0;i<256;i++){for(v=i,k=0;k<8;k++)v=v&1?(v>>1)^0xEDB88320UL:v>>1;t[i]=v;}while(n--)c=t[(c^*p++)&255]^(c>>8);return c;}
static BOOL crc_file(const WCHAR*p,DWORD*crc,DWORD*size){
 static BYTE b[32768];HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n,c=0xffffffffUL,z=0;BOOL ok;if(h==INVALID_HANDLE_VALUE)return FALSE;
 for(;;){n=0;ok=ReadFile(h,b,sizeof(b),&n,0);if(!ok||!n)break;c=crc_add(c,b,n);z+=n;}
 CloseHandle(h);*crc=~c;*size=z;return ok;
}
static const BYTE*num(const BYTE*p,DWORD base,DWORD*v){DWORD d;for(*v=0;;p++){d=*p>='0'&&*p<='9'?*p-'0':*p>='A'&&*p<='F'?*p-'A'+10U:99;if(d>=base)break;*v=*v*base+d;}return *p==' '?p+1:p;}
static BOOL pkg_check(void){
 static BYTE t[4096];WCHAR a[MAX_PATH],s[MAX_PATH+90];HANDLE h;DWORD n=0,i,crc,size,c,z,files=0,bad=0;const BYTE*p=t,*q;BOOL end=FALSE;
 sibling(a,L"SUMY.txt");h=CreateFileW(a,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h!=INVALID_HANDLE_VALUE){ReadFile(h,t,sizeof(t)-1,&n,0);CloseHandle(h);}t[n]=0;
 for(i=0;*p>' '&&i<COUNT(pkg_name)-1;p++)pkg_name[i++]=*p;
 pkg_name[i]=0;
 while(i&&*p=='\r'&&p[1]=='\n'){
  p+=2;q=p;
  if(p[0]=='K'&&p[1]=='O'&&p[2]=='N'&&p[3]=='I'&&p[4]=='E'&&p[5]=='C'&&p[6]==' '){num(num(p+7,10,&c),16,&crc);end=c==files&&crc==~crc_add(0xffffffffUL,t,(DWORD)(q-t));break;}
  p=num(num(p,16,&crc),10,&size);sibling(a,L"");i=wlen(a);{DWORD k=i;for(;*p>=' '&&i<MAX_PATH-1;p++)a[i++]=*p;a[i]=0;if(k==i)break;
   files++;c=z=0;if(!crc_file(a,&c,&z)||c!=crc||z!=size){bad++;s[0]=0;wcat(s,exists(a)?L"DAMAGED on the stick: ":L"MISSING on the stick: ");wcat(s,a+k);wcat(s,L", bytes ");wdec(s,z);wcat(s,L" of ");wdec(s,size);if(bad<5)rline(s);else log_line(s);}}      /* the box must fit on the screen with its button */
 }
 if(bad>4){s[0]=0;wcat(s,L"... and more: ");wdec(s,bad-4);rline(s);}
 if(!end)rline(L"DAMAGED on the stick: SUMY.txt (the list of files)");
 if(!end||bad){rline(L"The package on the stick is damaged, the radio was not changed. Unpack the ZIP again and eject the stick before pulling it out.");
  rline(L"Paczka na pendrivie jest uszkodzona, radia nie zmieniono. Rozpakuj ZIP jeszcze raz i wysun (odmontuj) pendrive przed wyjeciem.");return FALSE;}
 s[0]=0;wcat(s,L"Package ");wcat(s,pkg_name);wcat(s,L": files checked: ");wdec(s,files);wcat(s,L", all whole");rline(s);return TRUE;
}
#if NAV_MODE!=9
/* Can this radio start the program that was just copied? It answers with 77 and does nothing else. */
BOOL GetExitCodeProcess(HANDLE,DWORD*);
static BOOL trial(const WCHAR*exe){
 WCHAR cl[8],s[MAX_PATH+80];PROCESS_INFORMATION pi;DWORD code=0,e=0;
 wcpy(cl,L"proba");
 if(!CreateProcessW(exe,cl,0,0,FALSE,0,0,0,0,&pi))e=GetLastError();
 else{if(WaitForSingleObject(pi.process,10000)==0)GetExitCodeProcess(pi.process,&code);else{TerminateProcess(pi.process,1);code=99;}
  CloseHandle(pi.thread);CloseHandle(pi.process);}
 s[0]=0;wcat(s,L"Start test ");wcat(s,exe);if(code==77)wcat(s,L": OK");else{wcat(s,L": FAILED, error ");wdec(s,e);wcat(s,L", answer ");wdec(s,code);}rline(s);
 if(code!=77)rline(NAV_MODE==8?TR(L"Program nie startuje w tym radiu. Wyslij plik NavInstall-report.txt z pendrive.",L"This radio can not start the program. Please send NavInstall-report.txt from the stick."):L"Program nie startuje w tym radiu. Wyslij plik CarPlayInstall-report.txt z pendrive.");
 return code==77;
}
#endif
static BOOL muz_put(void){
 WCHAR a[MAX_PATH];sibling(a,L"Muzyka\\HyundaiMuzyka.exe");if(!exists(a)){rline(L"Music player: not in this package");return TRUE;}
 CreateDirectoryW(L"\\Storage Card\\HyundaiMuzyka",0);
 if(!copy_ok(a,MUZ_EXE)){rline(L"Music player: copy FAILED");return FALSE;}
 rline(L"Music player copied and verified (the music itself is not touched)");return TRUE;
}
#if NAV_MODE!=9
/* Android Auto service with the volume and the silence of the sound screen. Its folder is Hyundai148; the decoder and the key files
 * are not in this package: they come from the Android Auto already on the radio. When it is gone from the radio (the author's car, 2026-12-26: a test package said
 * "RESULT: OK" and Android Auto stayed off), the key files come from the folder AndroidAuto on the same stick and the decoder from the radio's own image. */
static BOOL aa_off;static const WCHAR*const key[]={L"hu_cert.der",L"hu_key.der"};
/* Is a key file whole? Only its frame is looked at (DER: one SEQUENCE exactly as long as the file), nothing of it goes into a report. An empty, cut or zeroed
 * file (a stick pulled out too early) used to be installed with "RESULT: OK" and Android Auto then stopped with an error. */
static BOOL key_whole(const WCHAR*p){
 BYTE b[4]={0};HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n=0,z;if(h==INVALID_HANDLE_VALUE)return FALSE;
 z=GetFileSize(h,0);ReadFile(h,b,4,&n,0);CloseHandle(h);return n==4&&b[0]==0x30&&(b[1]==0x82?((DWORD)b[2]<<8|b[3])+4==z:b[1]==0x81&&b[2]+3UL==z);
}
static BOOL keys_whole(const WCHAR*dir){WCHAR a[MAX_PATH];DWORD i;for(i=0;i<COUNT(key);i++){join(a,dir,key[i]);if(!key_whole(a))return FALSE;}return TRUE;}
/* From the folder AndroidAuto on the same stick; both or none. */
static BOOL keys_put(const WCHAR*dir){
 WCHAR root[MAX_PATH],a[MAX_PATH],b[MAX_PATH];DWORD i;
#if NAV_MODE==8
 sibling(root,L"Hyundai148");                                      /* put there by Przygotuj.bat */
#else
 sibling(root,L"");for(i=1;root[i]&&root[i]!=L'\\';i++);
 root[i]=0;wcat(root,L"\\AndroidAuto\\Hyundai148");
#endif
 if(!keys_whole(root))return FALSE;
 CreateDirectoryW(dir,0);
 for(i=0;i<COUNT(key);i++){join(a,root,key[i]);join(b,dir,key[i]);if(!copy_ok(a,b)){rline(L"Android Auto: copy FAILED (card full?)");return FALSE;}}
 return TRUE;
}
static BOOL aa_back(void){if(keys_put(AA_DIR)&&decoder_from_radio(AA_DIR))return TRUE;aa_off=TRUE;return FALSE;}
static BOOL aa_put(void){
 static const WCHAR*const prog[]={L"CAR.txt",L"HyundaiCapture103.dll",L"HyundaiTLS15.dll",L"HyundaiPlay103.exe",L"HyundaiTLSK.dll",L"HyundaiDiag103.exe"},*const own[]={L"DecodeFilter.dll",L"VideoRenderer.dll",L"hu_cert.der",L"hu_key.der"};
 WIN32_FIND_DATAW f;WCHAR a[MAX_PATH],b[MAX_PATH],from[MAX_PATH],p[MAX_PATH],best=0;HANDLE h;DWORD n;BOOL fresh,back=FALSE;
 sibling(a,L"AA\\HyundaiDiag103.exe");if(!exists(a)){rline(L"Android Auto service: not in this package");return TRUE;}
 h=FindFirstFileW(L"\\Storage Card\\Hyundai1*",&f);from[0]=0;
 if(h!=INVALID_HANDLE_VALUE){do{if(!(f.dwFileAttributes&0x10)||wlen(f.cFileName)!=10)continue;
   join(p,L"\\Storage Card",f.cFileName);join(b,p,L"CAR.txt");if(!exists(b))continue;
   n=(DWORD)(f.cFileName[7]-L'0')*100+(DWORD)(f.cFileName[8]-L'0')*10+(DWORD)(f.cFileName[9]-L'0');
   if(n>best){best=(WCHAR)n;wcpy(from,p);}}while(FindNextFileW(h,&f));FindClose(h);}
 if(!best){if(!aa_back())return TRUE;back=TRUE;best=148;wcpy(from,AA_DIR);rline(NAV_MODE==8?L"Android Auto: new on this radio":L"Android Auto was not on this radio: put back from the stick");}
 if(best>148){rline(L"Android Auto on this radio is newer: its service not changed");return TRUE;}
#if NAV_MODE==8
 for(n=0;n<2;n++){join(b,from,own[n]);if(!exists(b)&&!decoder_from_radio(from)){rline(L"The picture decoder was not found on the radio: make the official update first, then run this again.");rline(L"Nie znaleziono dekodera obrazu w radiu: zrob najpierw oficjalna aktualizacje radia.");return FALSE;}}
#endif
 for(n=0;n<2;n++){join(b,from,own[n]);if(!exists(b)){rline(L"Android Auto: a file is missing on the radio, service not changed. Run AndroidAuto\\NavInstall.exe first.");return FALSE;}}
 if(!keys_whole(from)){
  if(!keys_put(from)){rline(L"Android Auto: its key files (hu_cert.der, hu_key.der) on the radio are missing or damaged, and there are no whole ones in AndroidAuto on the stick. Service not changed.");return FALSE;}
  rline(L"Android Auto: the key files on the radio were damaged, put back from the stick");}
 join(b,AA_DIR,L"CAR.txt");fresh=!back&&!exists(b);CreateDirectoryW(AA_DIR,0);
 if(fresh){HANDLE m=CreateFileW(AA_NEW,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(m!=INVALID_HANDLE_VALUE)CloseHandle(m);
  for(n=0;n<COUNT(own);n++){join(a,from,own[n]);join(b,AA_DIR,own[n]);if(!copy_ok(a,b)){rline(L"Android Auto: copy FAILED (card full?), the old one stays");return FALSE;}}}
 else{join(b,AA_DIR,L"HyundaiDiag103.exe");if(exists(b)&&!same_file(a,b)&&!exists(AA_KEEP)&&!exists(AA_NEW)&&!copy_ok(b,AA_KEEP)){rline(L"Android Auto: no room for a copy of the old service, not changed");return FALSE;}}
 for(n=COUNT(prog);n-->0;){sibling(a,L"AA\\");wcat(a,prog[n]);join(b,AA_DIR,prog[n]);                          /* CAR.txt last: without it the folder is not used */
  if(!copy_ok(a,b)){WCHAR s[MAX_PATH+40];s[0]=0;wcat(s,L"Android Auto: copy FAILED: ");wcat(s,b);rline(s);return FALSE;}}
 join(b,AA_DIR,L"HyundaiDiag103.exe");
 if(!trial(b)){if(back){DeleteFileW(AA_DIR L"\\CAR.txt");return FALSE;}if(exists(AA_NEW))DeleteFileW(AA_DIR L"\\CAR.txt");else if(!exists(AA_KEEP)||!copy_ok(AA_KEEP,b))return FALSE;rline(L"Android Auto: the version from before is used again");return FALSE;}
 rline(L"Android Auto service copied and verified: \\Storage Card\\Hyundai148");return TRUE;
}
/* CarPlay to the card; *starts = this radio can start it (otherwise it stays switched off). */
static BOOL cp_put(BOOL*starts){
 WCHAR b[MAX_PATH],s[MAX_PATH+60];DWORD n;*starts=TRUE;
 for(n=0;n<COUNT(cp_files);n++){sibling(b,L"HyundaiCP\\");wcat(b,cp_files[n]);if(!exists(b)){s[0]=0;wcat(s,L"Missing on the stick: ");wcat(s,b);rline(s);return FALSE;}}
 CreateDirectoryW(CP_DIR,0);cp_path(b,cp_files[0]);DeleteFileW(b);
 for(n=COUNT(cp_files);n-->0;){WCHAR f[MAX_PATH];
  if(!n){cp_path(b,L"HyundaiCarPlay.exe");*starts=trial(b);if(!*starts){rline(L"CarPlay stays switched off.");break;}}
  sibling(f,L"HyundaiCP\\");wcat(f,cp_files[n]);cp_path(b,cp_files[n]);
  if(!copy_ok(f,b)){s[0]=0;wcat(s,L"Copy FAILED: ");wcat(s,b);rline(s);rline(L"Restart the radio, Go Out without pressing MAP or NAV first, and try again.");rline(L"Zrestartuj radio, wejdz w Go Out bez wciskania MAP i NAV i sprobuj ponownie.");return FALSE;}}
 cp_path(b,CP_OLD);DeleteFileW(b);if(*starts)rline(L"CarPlay copied and verified: \\Storage Card\\HyundaiCP");
 return TRUE;
}
#if NAV_MODE==5
static BOOL cp_install(void){
 WCHAR a[MAX_PATH],b[MAX_PATH];BOOL tlo=exists(L"\\Storage Card\\HyundaiNav\\Tlo\\HyundaiTlo.exe"),starts=TRUE;
 if(!exists(NAV_ORIG)||(exists(NAV_EXE)&&!is_ours(NAV_EXE))){rline(L"Run AndroidAuto\\NavInstall.exe first (the launcher is not installed)");rline(L"Najpierw uruchom AndroidAuto\\NavInstall.exe.");return FALSE;}
 sibling(a,tlo?L"HyundaiNav_Tlo.exe":L"HyundaiNav.exe");if(!is_ours(a)){rline(L"The launcher next to this program is missing");return FALSE;}
 if(!cp_put(&starts))return FALSE;
 if(!muz_put()||!aa_put()){rline(L"Launcher not changed. Restart the radio, Go Out without MAP and NAV, and try again.");return FALSE;}
 if(!same_file(a,NAV_EXE)){
  /* kept: the last launcher without CarPlay, never one of ours with it */
  if(exists(NAV_EXE)&&!has_mark(NAV_EXE,L"HyundaiCpCtl1",26)&&(!CopyFileW(NAV_EXE,CP_KEEP,FALSE)||!same_file(NAV_EXE,CP_KEEP))){rline(L"Could not keep a copy of the launcher - launcher not changed");return FALSE;}
  if(!put_launcher(a)){rline(L"Copy of the launcher FAILED");rline(is_ours(NAV_EXE)||(exists(CP_KEEP)&&put_launcher(CP_KEEP))?L"Previous launcher put back":L"Run AndroidAuto\\NavInstall.exe again");return FALSE;}}
 {WCHAR f[MAX_PATH];sibling(f,L"NavRestore.exe");join(b,OWN_DIR,L"NavRestore.exe");if(!copy_ok(f,b))rline(L"(NavRestore.exe was not copied to the radio: keep the one on the stick)");}
 rline(L"Launcher with CarPlay installed and verified. Restart the radio, then press MAP.");
 if(aa_off){rline(L"ATTENTION: Android Auto is NOT on this radio. Run AndroidAuto\\NavInstall.exe, then this program again.");rline(L"UWAGA: w radiu NIE MA Android Auto. Uruchom AndroidAuto\\NavInstall.exe, a potem jeszcze raz ten program.");}
 partly=aa_off?L"WITHOUT Android Auto":0;return starts;
}
#else
/* A release: everything for the phones in one go. The factory navigation is touched last, when all the rest is on the card and has been tried. */
static BOOL all_install(void){
 WCHAR a[MAX_PATH],b[MAX_PATH],s[200];BOOL starts;
 sibling(a,exists(L"\\Storage Card\\HyundaiNav\\Tlo\\HyundaiTlo.exe")?L"HyundaiNav_Tlo.exe":L"HyundaiNav.exe");if(!is_ours(a)){rline(L"The launcher next to this program is missing");return FALSE;}
 if(exists(NAV_ORIG)?exists(NAV_EXE)&&!is_ours(NAV_EXE):is_ours(NAV_EXE)){rline(exists(NAV_ORIG)?L"eXpedi_CE.exe is NOT the launcher and an .orig exists too - stop, nothing changed":L"eXpedi_CE.exe is the launcher but the .orig is missing - stop, nothing changed");return FALSE;}
 CreateDirectoryW(OWN_DIR,0);if(en)set_english(TRUE);
 if(!aa_put()){rline(L"The navigation was not changed. Restart the radio, Go Out without MAP and NAV, and try again.");return FALSE;}
 if(aa_off){
  sibling(b,L"Hyundai148");if(!keys_whole(b)){rline(L"The certificate files (hu_cert.der, hu_key.der) are missing in the folder Hyundai148 on the stick: prepare the stick with Przygotuj.bat.");rline(L"Brak certyfikatu na pendrivie: przygotuj pendrive programem Przygotuj.bat.");}
  else{rline(L"The picture decoder was not found on the radio: make the official update first, then run this again.");rline(L"Nie znaleziono dekodera obrazu w radiu: zrob najpierw oficjalna aktualizacje radia.");}
  rline(L"The navigation was not changed.");return FALSE;}
 if(!cp_put(&starts)){rline(L"The navigation was not changed.");return FALSE;}
 if(!exists(NAV_ORIG)){
  if(!MoveFileW(NAV_EXE,NAV_ORIG)){s[0]=0;wcat(s,L"Rename eXpedi_CE.exe -> eXpedi_CE.orig.exe FAILED, error ");wdec(s,GetLastError());rline(s);return FALSE;}
  rline(L"Original kept: eXpedi_CE.exe -> eXpedi_CE.orig.exe");
 }
 if(!same_file(a,NAV_EXE)&&!put_launcher(a)){
  s[0]=0;wcat(s,L"Copy of the launcher FAILED, error ");wdec(s,GetLastError());rline(s);
  if(!exists(NAV_EXE)||!is_ours(NAV_EXE)){DeleteFileW(NAV_EXE);rline(MoveFileW(NAV_ORIG,NAV_EXE)?L"Original put back":L"Could NOT put the original back - run NavRestore.exe");}
  return FALSE;}
 rline(L"Launcher installed: \\Storage Card\\LGENavi\\eXpedi_CE.exe (verified byte by byte)");
 {WCHAR f[MAX_PATH];sibling(f,L"NavRestore.exe");join(b,OWN_DIR,L"NavRestore.exe");if(!copy_ok(f,b))rline(L"(NavRestore.exe was not copied to the radio: keep the one on the stick)");}
 rline(TR(L"Zrestartuj radio. NAV = ekran glowny, MAP = obraz telefonu.",L"Restart the radio. NAV = home screen, MAP = picture of the phone."));
 if(!starts)partly=L"WITHOUT CarPlay";
 return TRUE;
}
#endif
#endif
#endif
#if NAV_MODE==6
BOOL RemoveDirectoryW(const WCHAR*);
/* Only CarPlay goes: its folder and the choice of its picture. The launcher (it shows no CarPlay without the mark), Android Auto and the music player stay as
 * they are. Until a test version the versions from before CarPlay were put back, which today would leave Android Auto without its library or bring back an old, damaged file. */
static BOOL cp_remove(void){
 static const WCHAR*const own[]={CP_OLD,L"para.bin",L"para.new",L"tozsamosc.bin",L"CarPlay-raport.txt",L"CarPlay-raport-1.txt",L"CarPlay-raport-2.txt",L"CarPlay-raport-3.txt",L"CPVideo32.txt"};      /* made by CarPlay itself */
 WCHAR b[MAX_PATH];DWORD n,left=0;
 cp_path(b,cp_files[0]);DeleteFileW(b);if(exists(b)){rline(L"Could not switch CarPlay off");return FALSE;}
 for(n=1;n<COUNT(cp_files);n++){cp_path(b,cp_files[n]);DeleteFileW(b);if(exists(b))left++;}
 for(n=0;n<COUNT(own);n++){cp_path(b,own[n]);DeleteFileW(b);if(exists(b))left++;}
 cp_choice();
 if(left)rline(L"CarPlay is off, but some of its files are in use. To remove them: restart the radio, Go Out without MAP and NAV, run this again.\r\nCarPlay wylaczony, czesc plikow jest w uzyciu. Aby je usunac: restart, Go Out bez MAP i NAV, uruchom ponownie.");else RemoveDirectoryW(CP_DIR);
 rline(L"CarPlay removed. Android Auto, the music player and the MAP button stay. Restart the radio.");return TRUE;
}
#endif
#if NAV_MODE==2||NAV_MODE==7||NAV_MODE==8||NAV_MODE==9
/* The radio program of firmware 8.2.6, GEN15 (tested in a car; byte-identical in 8.2.5 and 8.2.7, also in the Kia updates): size and a checksum
 * over its 32-bit words. Another file = another radio or version: nothing is installed. */
#define LISA_SIZE 723456UL
#define LISA_HASH 0x915d6db1UL
static BOOL right_radio(void){
 static DWORD buf[8192];static const WCHAR p[]=L"\\Storage Card\\System\\Lisa.exe";HANDLE f=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD n,i,size,x=0;WCHAR s[200];
 if(f==INVALID_HANDLE_VALUE){rline(L"\\Storage Card\\System\\Lisa.exe not found");return FALSE;}
 size=GetFileSize(f,0);
 for(;;){n=0;if(!ReadFile(f,buf,sizeof(buf),&n,0)||!n)break;for(i=0;i<n/4;i++)x=((x<<5)|(x>>27))^buf[i];}
 CloseHandle(f);s[0]=0;wcat(s,L"Radio program Lisa.exe: size ");wdec(s,size);wcat(s,L", checksum ");whex(s,x);rline(s);
 return size==LISA_SIZE&&x==LISA_HASH;
}
#endif
#if NAV_MODE==2
/* Copies the Android Auto folder next to this program (Hyundai1xx with CAR.txt) to \Storage Card and checks it. */
static BOOL copy_aa(void){
 WIN32_FIND_DATAW f;HANDLE h;WCHAR pat[MAX_PATH],name[MAX_PATH],a[MAX_PATH],b[MAX_PATH],dst[MAX_PATH],s[MAX_PATH+60];DWORD n=0;BOOL ok=TRUE,from_radio=FALSE;
 static const WCHAR*const need[]={L"CAR.txt",L"PRZEKAZNIK.txt",L"HyundaiDiag103.exe",L"HyundaiCapture103.dll",L"HyundaiTLS15.dll",L"HyundaiPlay103.exe",L"DecodeFilter.dll",L"VideoRenderer.dll",L"hu_cert.der",L"hu_key.der"};
 sibling(pat,L"Hyundai1*");h=FindFirstFileW(pat,&f);name[0]=0;
 if(h!=INVALID_HANDLE_VALUE){do{if((f.dwFileAttributes&0x10)&&wlen(f.cFileName)==10)wcpy(name,f.cFileName);}while(FindNextFileW(h,&f));FindClose(h);}
 if(!name[0]){rline(L"Android Auto folder Hyundai1xx not found next to this program");return FALSE;}
 dst[0]=0;wcat(dst,L"\\Storage Card\\");wcat(dst,name);
 for(n=0;n<COUNT(need);n++){sibling(a,name);wcat(a,L"\\");wcat(a,need[n]);if(!exists(a)&&(n==6||n==7)){from_radio=TRUE;continue;}if(!exists(a)){s[0]=0;wcat(s,L"Missing on the stick: ");wcat(s,a);rline(s);ok=FALSE;}}
 if(!ok)return FALSE;
 CreateDirectoryW(dst,0);
 if(from_radio&&!decoder_from_radio(dst)){rline(L"The picture decoder was not found on the radio: put NK.bin (see the manual) next to NavInstall.exe");rline(L"Nie znaleziono dekodera obrazu w radiu: skopiuj NK.bin obok NavInstall.exe (opis w instrukcji).");return FALSE;}
 /* CAR.txt last: the launcher uses the folder only when everything else is there */
 for(n=COUNT(need);n-->0;){
  sibling(a,name);wcat(a,L"\\");wcat(a,need[n]);b[0]=0;wcat(b,dst);wcat(b,L"\\");wcat(b,need[n]);
  if(from_radio&&(n==6||n==7))continue;
  if(same_file(a,b))continue;
  if(!CopyFileW(a,b,FALSE)||!same_file(a,b)){s[0]=0;wcat(s,L"Copy FAILED (card full or file in use?): ");wcat(s,b);rline(s);return FALSE;}
 }
 s[0]=0;wcat(s,L"Android Auto copied and verified: ");wcat(s,dst);rline(s);return TRUE;
}
#endif
#if NAV_MODE==7||NAV_MODE==9
static BOOL map_no;                                                /* the user said no: not a failure */
static void map_mb(WCHAR*s,const WCHAR*before,DWORD mb){wcat(s,before);wdec(s,mb);wcat(s,L" MB");}
/* The new names, or the old ones back. A folder in use or a full card: everything as it was. */
static BOOL map_switch(BOOL off){
 const WCHAR*const*a=off?map_on:map_off,*const*b=off?map_off:map_on;DWORD i;WCHAR s[160];
 for(i=0;i<2;i++){
  if(!exists(a[i]))continue;
  if(!off)RemoveDirectoryW(b[i]);                                 /* only an empty one goes */
  if(!MoveFileW(a[i],b[i])){
   s[0]=0;wcat(s,L"Rename FAILED: ");wcat(s,a[i]);wcat(s,L", error ");wdec(s,GetLastError());rline(s);
   if(i&&off&&!exists(a[0]))MoveFileW(b[0],a[0]);
   if(off)CreateDirectoryW(map_on[1],0);
   return FALSE;}
 }
 if(off)CreateDirectoryW(map_on[1],0);
 return TRUE;
}
static BOOL maps_delete(void){
 WCHAR s[160];DWORD k;map_left=0;
 for(k=0;k<2;k++)if(exists(map_off[k])&&!MoveFileW(map_off[k],map_del[k])){rline(L"Rename before the deletion FAILED: nothing deleted");return FALSE;}
 for(k=0;k<2;k++)if(exists(map_del[k])){map_walk(map_del[k],TRUE,0);if(!RemoveDirectoryW(map_del[k]))map_left++;}
 s[0]=0;if(map_left){wcat(s,L"NOT deleted yet: ");wdec(s,map_left);wcat(s,L". Restart the radio, Go Out without MAP and NAV, run this again.");rline(s);return FALSE;}
 map_mb(s,L"Maps deleted. Free on that card: ",map_free());rline(s);rline(TR(L"Miejsce jest gotowe na muzyke: Muzyka, Kopiuj nowa muzyke z pendrive'a.",L"The space is ready for music: Music, Copy new music from the stick."));return TRUE;
}
static BOOL maps(const WCHAR*title){
 WCHAR s[700],p[MAX_PATH];static const WCHAR bom[]={0xfeff,0};BOOL on,off;DWORD free0=map_free();int k;
 if(exists(map_del[0])||exists(map_del[1])){                      /* the ignition went off in the middle */
  rline(L"An interrupted deletion of the maps was found.");
  if(MessageBoxW(0,TR(L"Poprzednie usuwanie map zostalo przerwane.\r\nDokonczyc?",L"The last deletion of the maps was interrupted.\r\nFinish it?"),title,MB_YESNO)!=IDYES){rline(L"Nothing changed");map_no=TRUE;return FALSE;}
  return maps_delete();}
 if(exists(map_off[0])&&!exists(map_off[1])&&exists(MAP_VER)&&!exists(map_on[0]))MoveFileW(map_off[0],map_on[0]);      /* step 1 was interrupted between its two renames */
 on=exists(MAP_VER);off=exists(map_off[0])||exists(map_off[1]);
 if(!on&&!off){s[0]=0;map_mb(s,L"No factory maps on this radio (\\Storage Card4\\LGENavi\\LIMF). Free: ",free0);rline(s);rline(L"W radiu nie ma juz fabrycznych map.");return TRUE;}
 sibling(p,off?L"MapyRadia-spis-wylaczone.txt":L"MapyRadia-spis.txt");map_list=CreateFileW(p,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);map_put(bom);
 map_count(off?map_off:map_on);if(map_list!=INVALID_HANDLE_VALUE)CloseHandle(map_list);
 s[0]=0;wcat(s,off?L"Maps switched off: files ":L"Maps: files ");wdec(s,map_files);map_mb(s,L", ",map_kb/1024);map_mb(s,L", free on that card ",free0);rline(s);
 if(!off){
  s[0]=0;map_mb(s,TR(L"KROK 1 z 2: PROBA BEZ MAP\r\n\r\nMapy fabrycznej nawigacji zajmuja ",L"STEP 1 of 2: A TRIAL WITHOUT MAPS\r\n\r\nThe maps of the factory navigation take "),map_kb/1024);
  wcat(s,TR(L".\r\nTeraz zostana tylko wylaczone. Nic nie jest kasowane,\r\ndrugie uruchomienie tego programu moze je wlaczyc z powrotem.\r\n\r\nWylaczyc mapy na probe?",L".\r\nNow they are only switched off. Nothing is deleted,\r\nrun this program again to switch them back on.\r\n\r\nSwitch the maps off for a trial?"));
  if(MessageBoxW(0,s,title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user, the maps stay");map_no=TRUE;return FALSE;}
  if(!map_switch(TRUE)){rline(L"The maps stay as they were");return FALSE;}
  rline(L"Maps switched off, nothing deleted.");rline(TR(L"Zrestartuj radio i pojezdzij: radio, telefon, CarPlay, Android Auto, kamera. Potem uruchom ten program znowu: usunie mapy albo je przywroci.",L"Restart the radio and use it for a while. Then run this program again: it deletes the maps or puts them back."));return TRUE;
 }
 s[0]=0;map_mb(s,TR(L"KROK 2 z 2\r\n\r\nMapy sa wylaczone na probe, zajmuja ",L"STEP 2 of 2\r\n\r\nThe maps are switched off for a trial, they take "),map_kb/1024);
 wcat(s,on?TR(L".\r\nW radiu sa tez nowsze, wlaczone mapy.\r\n\r\nTak = USUN te stare na zawsze\r\nNie albo Anuluj = zostaw",L".\r\nNewer maps are on the radio as well.\r\n\r\nYes = DELETE the old ones for good\r\nNo or Cancel = leave them"):
  TR(L".\r\n\r\nTak = USUN je na zawsze\r\nNie = wlacz mapy z powrotem\r\nAnuluj = zostaw wylaczone",L".\r\n\r\nYes = DELETE them for good\r\nNo = switch the maps back on\r\nCancel = leave them switched off"));
 k=MessageBoxW(0,s,title,3);
 if(k==7&&!on){if(!map_switch(FALSE)||!exists(MAP_VER)){rline(L"The maps could NOT be switched back on completely");return FALSE;}rline(L"Maps switched on again.");return TRUE;}
 if(k!=IDYES){rline(L"Nothing changed");map_no=TRUE;return FALSE;}
 if(MessageBoxW(0,TR(L"NA PEWNO USUNAC MAPY?\r\n\r\nTego nie da sie cofnac. Mapy wroca tylko z oficjalnej aktualizacji\r\n(pendrive z programu Navigation Updater). Ona sformatuje te karte,\r\nwiec skasuje tez muzyke, ktora tu wgrasz.\r\n\r\nUsunac?",
  L"DELETE THE MAPS FOR SURE?\r\n\r\nThis can not be undone. Only the official update brings them back\r\n(a stick made by Navigation Updater). It formats this card,\r\nso it also deletes the music you put here.\r\n\r\nDelete?"),title,MB_YESNO)!=IDYES){rline(L"Nothing changed");map_no=TRUE;return FALSE;}
 return maps_delete();
}
#endif
#if NAV_MODE==9
/* Two extras nobody needs for Android Auto or CarPlay, each with its own question. */
static BOOL extras(const WCHAR*title){
 WCHAR a[MAX_PATH];BOOL ok=TRUE,have=exists(MUZ_EXE),same;
 sibling(a,L"Muzyka\\HyundaiMuzyka.exe");same=have&&same_file(a,MUZ_EXE);
 if(same){
  if(MessageBoxW(0,TR(L"1 z 2: ODTWARZACZ MUZYKA\r\n\r\nJest juz w radiu.\r\n\r\nTak = usun odtwarzacz (Twoja muzyka zostaje)\r\nNie = zostaw go",L"1 of 2: MUSIC PLAYER\r\n\r\nIt is on the radio already.\r\n\r\nYes = remove the player (your music stays)\r\nNo = keep it"),title,MB_YESNO)!=IDYES)rline(L"Music player: stays");
  else{ok=DeleteFileW(MUZ_EXE);rline(ok?L"Music player removed. The music files stay.":L"Music player: in use, NOT removed. Restart the radio, Go Out without MAP and NAV, and try again.");}
 }else if(MessageBoxW(0,have?TR(L"1 z 2: ODTWARZACZ MUZYKA\r\n\r\nW radiu jest inna wersja.\r\nZaktualizowac?",L"1 of 2: MUSIC PLAYER\r\n\r\nThere is another version on the radio.\r\nUpdate it?"):TR(L"1 z 2: ODTWARZACZ MUZYKA (dodatek)\r\n\r\nOdtwarza pliki MP3 z karty radia, bez telefonu.\r\nNa ekranie glownym pojawi sie przycisk Muzyka.\r\n\r\nZainstalowac?",L"1 of 2: MUSIC PLAYER (extra)\r\n\r\nPlays MP3 files from the radio's card, without a phone.\r\nA Music button appears on the home screen.\r\n\r\nInstall it?"),title,MB_YESNO)!=IDYES)rline(L"Music player: not installed");
 else ok=muz_put();
 if(!maps(title)&&!map_no)ok=FALSE;
 return ok;
}
#endif
static void finish(const WCHAR*title,BOOL ok){
 if(ok&&partly){WCHAR s[80];s[0]=0;wcat(s,L"RESULT: PARTLY - ");wcat(s,partly);wcat(s,L" (see above)");rline(s);}else rline(ok?L"RESULT: OK":L"RESULT: NOT DONE (nothing broken - see the lines above)");
 MessageBoxW(0,rep,title,0);
 if(logh!=INVALID_HANDLE_VALUE)CloseHandle(logh);
 ExitProcess(ok?0:1);
}
void WINAPI DiagEntry(void){
 WCHAR p[MAX_PATH],src[MAX_PATH],s[300];BOOL ok=FALSE;
 sibling(p,L"ENGLISH.txt");en=exists(p)||exists(EN_FILE);
#if NAV_MODE==2
 const WCHAR*title=TR(L"HyundaiNav - instalacja",L"HyundaiNav - installation");
 sibling(p,L"NavInstall-report.txt");log_open(p,FALSE);
 rline(L"HyundaiNav stage 4 - install (MAP/NAV button launcher and Android Auto)");
 sibling(src,L"HyundaiNav.exe");
 if(!is_ours(src)){rline(L"HyundaiNav.exe next to this program is missing or not the launcher");finish(title,FALSE);return;}
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!right_radio()){rline(L"The radio program Lisa.exe is not the one this was tested with (GEN15, firmware 8.2.6; 8.2.5 and 8.2.7 have the same file) - not compatible, nothing changed.");rline(L"Program radia Lisa.exe jest inny niz w sprawdzonej wersji (GEN15, 8.2.6; w 8.2.5 i 8.2.7 jest taki sam) - niezgodne, niczego nie zmieniono.");finish(title,FALSE);return;}
 if(!exists(NAV_EXE)&&!exists(NAV_ORIG)){rline(L"\\Storage Card\\LGENavi\\eXpedi_CE.exe not found - wrong radio? nothing changed");finish(title,FALSE);return;}
 if(!close_nav(title)){rline(L"The navigation is still running - nothing changed");finish(title,FALSE);return;}
 if(!exists(NAV_EXE)&&!exists(NAV_ORIG)){rline(L"\\Storage Card\\LGENavi\\eXpedi_CE.exe not found - wrong radio? nothing changed");finish(title,FALSE);return;}
 if(MessageBoxW(0,TR(L"EKSPERYMENT - instalujesz na wlasna odpowiedzialnosc.\r\n(EXPERIMENTAL - install at your own risk.)\r\n\r\nZainstalowac Android Auto pod przyciskiem MAP?\r\nOryginalna nawigacja zostanie zachowana jako eXpedi_CE.orig.exe\r\n(przywrocenie: NavRestore.exe).",L"EXPERIMENTAL - install at your own risk.\r\n\r\nInstall Android Auto under the MAP button?\r\nThe original navigation is kept as eXpedi_CE.orig.exe\r\n(to restore it: NavRestore.exe)."),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 if(exists(NAV_ORIG)&&exists(NAV_EXE)&&!is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is NOT the launcher and an .orig exists too - stop, nothing changed");finish(title,FALSE);return;}
 CreateDirectoryW(OWN_DIR,0);if(en)set_english(TRUE);
 if(!copy_aa()){rline(L"Launcher not changed");finish(title,FALSE);return;}
 if(exists(NAV_ORIG)){
  rline(L"eXpedi_CE.orig.exe already there (reinstall)");
  if(exists(NAV_EXE)&&!is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is NOT the launcher and an .orig exists too - stop, nothing changed");finish(title,FALSE);return;}
 }else{
  if(is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is the launcher but the .orig is missing - stop");finish(title,FALSE);return;}
  if(!MoveFileW(NAV_EXE,NAV_ORIG)){s[0]=0;wcat(s,L"Rename eXpedi_CE.exe -> eXpedi_CE.orig.exe FAILED, error ");wdec(s,GetLastError());rline(s);finish(title,FALSE);return;}
  rline(L"Original kept: eXpedi_CE.exe -> eXpedi_CE.orig.exe");
 }
 if(!put_launcher(src)){
  s[0]=0;wcat(s,L"Copy of the launcher FAILED, error ");wdec(s,GetLastError());rline(s);
  if(!exists(NAV_EXE)||!is_ours(NAV_EXE)){DeleteFileW(NAV_EXE);rline(MoveFileW(NAV_ORIG,NAV_EXE)?L"Original put back":L"Could NOT put the original back - run NavRestore.exe");}
  finish(title,FALSE);return;
 }
 rline(L"Launcher installed: \\Storage Card\\LGENavi\\eXpedi_CE.exe (verified byte by byte)");
 sibling(src,L"NavRestore.exe");p[0]=0;wcat(p,OWN_DIR);wcat(p,L"\\NavRestore.exe");
 rline(CopyFileW(src,p,FALSE)?L"Restore program copied to \\Storage Card\\HyundaiNav\\NavRestore.exe":L"(restore program not copied - keep it on the stick)");
 rline(L"Restart the radio; the MAP button then opens Android Auto. Log: \\Storage Card\\HyundaiNav\\nav_log.txt");
 ok=TRUE;finish(title,ok);
#elif NAV_MODE==7
 const WCHAR*title=TR(L"Mapy fabrycznej nawigacji",L"Maps of the factory navigation");
 (void)src;(void)s;sibling(p,L"MapyRadia-report.txt");log_open(p,TRUE);rline(L"HyundaiNav - maps of the factory navigation");
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!right_radio()){rline(L"The radio program is not the one this was made for (GEN15, 8.2.5 to 8.2.7): nothing changed.");finish(title,FALSE);return;}
 if(!exists(NAV_ORIG)||!is_ours(NAV_EXE)){rline(L"The launcher is not installed: the factory navigation would look for its maps. Nothing changed.");rline(L"Najpierw zainstaluj starter (CarPlayInstall.exe).");finish(title,FALSE);return;}
 if(FindWindowW(L"OBSERVER",0)||FindWindowW(L"WRAITH",0)||!close_nav(title)){rline(L"The navigation is still running: restart the radio, Go Out without MAP and NAV, run this again. Nothing changed.");finish(title,FALSE);return;}
 ok=maps(title);finish(title,ok);
#elif NAV_MODE==8
 const WCHAR*title=TR(L"Android Auto i CarPlay - instalacja",L"Android Auto and CarPlay - installation");
 (void)src;s[0]=0;sibling(p,L"NavInstall-report.txt");log_open(p,FALSE);rline(L"HyundaiNav - install Android Auto, CarPlay and the launcher (NAV and MAP buttons)");
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!right_radio()){rline(L"The radio program Lisa.exe is not the one this was tested with (GEN15, firmware 8.2.6; 8.2.5 and 8.2.7 have the same file) - not compatible, nothing changed.");rline(L"Program radia Lisa.exe jest inny niz w sprawdzonej wersji (GEN15, 8.2.6; w 8.2.5 i 8.2.7 jest taki sam) - niezgodne, niczego nie zmieniono.");finish(title,FALSE);return;}
 if(!exists(NAV_EXE)&&!exists(NAV_ORIG)){rline(L"\\Storage Card\\LGENavi\\eXpedi_CE.exe not found - wrong radio? nothing changed");finish(title,FALSE);return;}
 if(!pkg_check()){finish(title,FALSE);return;}
 if(!close_nav(title)){rline(L"The navigation is still running - nothing changed");finish(title,FALSE);return;}
 wcat(s,TR(L"Wersja ",L"Version "));wcat(s,pkg_name);
 wcat(s,TR(L"\r\nEKSPERYMENT - instalujesz na wlasna odpowiedzialnosc.\r\n(EXPERIMENTAL - install at your own risk.)\r\n\r\nZainstalowac Android Auto i CarPlay (przyciski NAV i MAP)?\r\nFabryczna nawigacja przestanie byc dostepna. Jej program zostanie\r\nw radiu, przywraca go NavRestore.exe.",L"\r\nEXPERIMENTAL - install at your own risk.\r\n\r\nInstall Android Auto and CarPlay (NAV and MAP buttons)?\r\nThe factory navigation will not be available any more. Its program\r\nstays on the radio, NavRestore.exe brings it back."));
 if(MessageBoxW(0,s,title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 ok=all_install();finish(title,ok);
#elif NAV_MODE==9
 const WCHAR*title=TR(L"Dodatki: Muzyka i mapy",L"Extras: music and maps");
 (void)src;(void)s;sibling(p,L"DodatkiInstall-report.txt");log_open(p,TRUE);rline(L"HyundaiNav - extras: music player, maps of the factory navigation");
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!right_radio()){rline(L"The radio program is not the one this was made for (GEN15, 8.2.5 to 8.2.7): nothing changed.");finish(title,FALSE);return;}
 if(!exists(NAV_ORIG)||!is_ours(NAV_EXE)){rline(L"Android Auto and CarPlay are not installed yet: run AndroidAuto\\NavInstall.exe first. Nothing changed.");rline(L"Najpierw uruchom AndroidAuto\\NavInstall.exe.");finish(title,FALSE);return;}
 if(!pkg_check()){finish(title,FALSE);return;}
 if(FindWindowW(L"OBSERVER",0)||FindWindowW(L"WRAITH",0)||!close_nav(title)){rline(L"The navigation is still running: restart the radio, Go Out without MAP and NAV, run this again. Nothing changed.");finish(title,FALSE);return;}
 ok=extras(title);if(ok)rline(TR(L"Zrestartuj radio.",L"Restart the radio."));finish(title,ok);
#elif NAV_MODE==4
 const WCHAR*title=TR(L"Wyglad radia",L"Look of the radio");
 (void)src;(void)s;
 sibling(p,L"TloInstall-report.txt");log_open(p,FALSE);rline(L"HyundaiNav - look of the radio screens, version 3.2");
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!close_nav(title)){rline(L"The navigation is still running - nothing changed");finish(title,FALSE);return;}
 if(MessageBoxW(0,TR(L"Wybor wygladu ekranow radia (menu pod przyciskiem MAP).\r\nWybrany wyglad zmieni pliki grafik radia, oryginaly zostana w kopii.\r\nZainstalowac?",L"Looks for the radio screens (menu under the MAP button).\r\nA chosen look changes the graphics files of the radio, the originals are kept in a copy.\r\nInstall?"),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 ok=tlo_install();if(ok)rline(L"Restart the radio, then: MAP, Menu, Tlo.");
 finish(title,ok);
#elif NAV_MODE==5||NAV_MODE==6
 const WCHAR*title=NAV_MODE==5?TR(L"CarPlay - instalacja",L"CarPlay - installation"):TR(L"CarPlay - usuwanie",L"CarPlay - removal");
 (void)src;s[0]=0;
#if NAV_MODE==5
 sibling(p,L"CarPlayInstall-report.txt");log_open(p,FALSE);rline(L"HyundaiNav - install CarPlay, Android Auto and Muzyka");
#else
 sibling(p,L"CarPlayUsun-report.txt");log_open(p,FALSE);rline(L"HyundaiNav - remove CarPlay");
#endif
 if(FindWindowW(L"LISA",0)){rline(L"Lisa (radio program) is running: run this in Windows CE mode (Go Out)");finish(title,FALSE);return;}
 if(!close_nav(title)){rline(L"The navigation is still running - nothing changed");finish(title,FALSE);return;}
#if NAV_MODE==5
 if(!pkg_check()){finish(title,FALSE);return;}
 wcat(s,pkg_name);wcat(s,L"\r\n");
 wcat(s,TR(L"EKSPERYMENT - instalujesz na wlasna odpowiedzialnosc.\r\n\r\nZainstalowac CarPlay, ekran Dzwiek i przycisk Muzyka\r\nobok Android Auto (przycisk MAP)?",L"EXPERIMENTAL - install at your own risk.\r\n\r\nInstall CarPlay, the Sound screen and the Music button\r\nnext to Android Auto (MAP button)?"));
 if(MessageBoxW(0,s,title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 ok=cp_install();
#else
 if(MessageBoxW(0,TR(L"Usunac CarPlay z radia? Android Auto zostanie.",L"Remove CarPlay from the radio? Android Auto stays."),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}
 ok=cp_remove();
#endif
 finish(title,ok);
#else
 const WCHAR*title=TR(L"HyundaiNav - przywracanie",L"HyundaiNav - restore");
 sibling(p,L"NavRestore-report.txt");log_open(p,FALSE);
 rline(L"HyundaiNav - restore the original navigation (eXpedi_CE.orig.exe -> eXpedi_CE.exe)");
 if(!exists(NAV_ORIG)){rline(exists(NAV_EXE)&&!is_ours(NAV_EXE)?L"Nothing to do: the original eXpedi_CE.exe is in place":L"eXpedi_CE.orig.exe not found - nothing changed");finish(title,!is_ours(NAV_EXE)&&exists(NAV_EXE));return;}
 if(!close_nav(title)){rline(L"The launcher/navigation is still running - nothing changed");finish(title,FALSE);return;}
 if(exists(NAV_EXE)&&!is_ours(NAV_EXE)){rline(L"eXpedi_CE.exe is not the launcher - not touching it");finish(title,FALSE);return;}
 {BOOL gone=!exists(MAP_VER),off=exists(map_off[1]);if(gone)rline(off?L"The factory maps are switched off (DodatkiInstall.exe switches them on again)":L"There are no factory maps on this radio");
 if(MessageBoxW(0,!gone?TR(L"Przywrocic oryginalna nawigacje (eXpedi_CE.exe)?",L"Restore the original navigation (eXpedi_CE.exe)?"):
   off?TR(L"UWAGA: mapy fabrycznej nawigacji sa wylaczone.\r\nNajpierw wlacz je programem DodatkiInstall.exe.\r\n\r\nPrzywrocic oryginalna nawigacje mimo to?",L"ATTENTION: the maps of the factory navigation are switched off.\r\nSwitch them on with DodatkiInstall.exe first.\r\n\r\nRestore the original navigation anyway?"):
   TR(L"UWAGA: w radiu nie ma map fabrycznej nawigacji.\r\nMapy wroca tylko z oficjalnej aktualizacji. Bez nich\r\nfabryczna nawigacja nie bedzie prowadzic, a Android Auto\r\ni CarPlay znikna spod przycisku MAP.\r\n\r\nPrzywrocic oryginalna nawigacje mimo to?",L"ATTENTION: the maps of the factory navigation are not on this radio.\r\nOnly the official update brings them back. Without them\r\nthe factory navigation can not guide, and Android Auto\r\nand CarPlay are gone from the MAP button.\r\n\r\nRestore the original navigation anyway?"),title,MB_YESNO)!=IDYES){rline(L"Cancelled by the user");finish(title,FALSE);return;}}
 if(exists(NAV_EXE)&&!DeleteFileW(NAV_EXE)){s[0]=0;wcat(s,L"Removing the launcher FAILED, error ");wdec(s,GetLastError());rline(s);finish(title,FALSE);return;}
 if(!MoveFileW(NAV_ORIG,NAV_EXE)){s[0]=0;wcat(s,L"Rename .orig -> eXpedi_CE.exe FAILED, error ");wdec(s,GetLastError());rline(s);finish(title,FALSE);return;}
 rline(L"Original navigation restored. Restart the radio.");
 ok=TRUE;finish(title,ok);
#endif
}
#endif
