/* HyundaiMuzyka - music player for the Hyundai i40 GEN15 radio (fw 8.2.6), opened from the launcher's menu (Muzyka).
 *
 * MP3 files from \Storage Card4\Muzyka, \Storage Card\Muzyka or a USB stick (\MD\Muzyka); folders, queue, shuffle,
 * repeat, jump, resume where it stopped. Sound: wave device 0, heard while the radio's source is Bluetooth or USB.
 * One source at a time (unless Mix is on): Play pauses the phone / the radio's USB player, or switches FM/AM to
 * Bluetooth first; a source chosen on the radio pauses us; paused and hidden gives the sound back as it was.
 * Copies new music from the stick to the radio card.
 * The launcher decides when the window is on the screen (shared block muzctl.h); the player keeps playing when hidden.
 * Log: \Storage Card\HyundaiMuzyka\muzyka_log.txt. Texts on the screen are ASCII (the radio's font). */
#include "muz_audio.h"
#define NAV_TLO 1
static const WCHAR OWN_DIR[]=L"\\Storage Card\\HyundaiNav";        /* the launcher's folder: looks (Tlo) and language */
#include "nav_ui.h"
HANDLE GetCurrentThread(void);
#define MUZ_DIR L"\\Storage Card\\HyundaiMuzyka"
static BOOL en;
#define TR(p,e) (en?(e):(p))
static HWND wnd;static MUZCTL*muz;static MUZCTL muz_dummy;static BOOL shown;
static HANDLE fnt[3];
#define F_BIG 0
#define F_MID 1
#define F_SMALL 2
#define WHITE 0x00faf5f2UL
#define DARK 0x001c1410UL
#define AMBER 0x0050c8ffUL

/* ================= drawing ================= */
/* The radio's own face, asked for exactly as its own screens do (GUI_WIDGET_Font_Initialize in Bart and Mona15). Until a test version this was HDB: that file is on the
 * card, but nothing loads it, so Windows CE silently took Tahoma (photo from the car 2026-12-26). HDR is loaded at the start of the radio and has all Polish letters. */
static void fonts(void){
 static const LONG px[3]={30,22,18};LOGFONT_ f;DWORD i;
 for(i=0;i<3;i++){memset(&f,0,sizeof(f));f.height=-px[i];f.weight=400;f.outp=1;f.clip=2;f.quality=4;f.pitch=2;wcpy(f.face,L"HDR");fnt[i]=CreateFontIndirectW(&f);}
}
/* What Windows CE really took, once, for the log. */
int GetTextFaceW(HDC,int,WCHAR*);
static void font_note(HDC dc){static BOOL done;WCHAR n[40];HANDLE old;if(done||!fnt[0])return;done=TRUE;old=SelectObject(dc,fnt[0]);n[0]=0;GetTextFaceW(dc,40,n);SelectObject(dc,old);note2(L"Font:",n);}
/* Text in a box: how = DT_ flags (single line by default, clipped to the box, '&' shown as it is). */
static void txt(HDC dc,LONG l,LONG t,LONG r,LONG b,const WCHAR*s,int size,DWORD col,UINT how){
 RECT q;HANDLE old=fnt[size]?SelectObject(dc,fnt[size]):0;static WCHAR z[400];DWORD i;
 for(i=0;s[i]&&i<399;i++){WCHAR c=s[i];z[i]=c==0x2013||c==0x2014?L'-':c==0x201E||c==0x201C||c==0x201D?L'"':c==0x2018||c==0x2019||c==0x201A?L'\'':c;}      /* the face has no long dashes and low quotes */
 z[i]=0;s=z;
 how|=0x800;if(!(how&0x10))how|=0x24;                             /* DT_NOPREFIX; DT_SINGLELINE|DT_VCENTER unless word-wrapped */
 q.left=l;q.top=t;q.right=r;q.bottom=b;SetTextColor(dc,col);DrawTextW(dc,s,-1,&q,how);
 if(old)SelectObject(dc,old);
}
static void btxt(HDC dc,const RECT*r,const WCHAR*s,int size,BOOL dark){txt(dc,r->left+6,r->top,r->right-6,r->bottom,s,size,dark?DARK:WHITE,1);}
static BOOL inr(const RECT*r,LONG x,LONG y){return x>=r->left&&x<r->right&&y>=r->top&&y<r->bottom;}

/* ================= state ================= */
enum {S_LIB,S_NOW,S_COPY};
static int screen=S_LIB;
static WCHAR cur_dir[MAX_PATH];                /* "" = the list of places */
static LONG top_row;                           /* first row on the screen */
static WCHAR q_root[MAX_PATH];                 /* what the queue was made of */
static DWORD q_pos,q_valid;                    /* position in q_order */
static BOOL shuffle;static DWORD repeat=1;     /* 0 off, 1 all, 2 this one */
static DWORD bad_run;                          /* files in a row that could not be played */
static BOOL playing_wanted;                    /* the user wants music (not paused by the user) */
static BOOL auto_paused;                       /* paused because the radio left the Bluetooth source */
static TRACKINFO now_ti;static WCHAR now_path[MAX_PATH];
static DWORD last_save,last_perf,last_pos_saved,last_logcopy;

static const struct {const WCHAR*path,*pl,*en;} places[]={
 {L"\\Storage Card4\\Muzyka",L"Karta radia",L"Radio card"},
 {L"\\Storage Card\\Muzyka",L"Karta radia (2)",L"Radio card (2)"},
 {L"\\MD\\Muzyka",L"Pendrive",L"USB stick"}};
#define STICK_MUSIC L"\\MD\\Muzyka"
static BOOL exists(const WCHAR*p){return GetFileAttributesW(p)!=0xffffffffUL;}
static const WCHAR*card_root(void){return exists(L"\\Storage Card4")?L"\\Storage Card4":L"\\Storage Card";}
static DWORD free_mb(const WCHAR*root){ULI_ a,b,c;if(!GetDiskFreeSpaceExW(root,&a,&b,&c))return 0;return (a.hi<<12)|(a.lo>>20);}

/* ---- the radio's audio source (Lisa: StatusBarSharedMemory byte 0; 5 = Bluetooth) ---- */
static const volatile BYTE*src_mem;static DWORD src_now=99,src_cand=99,src_count,src_tick;
static const WCHAR*src_name(DWORD s){static const WCHAR*const n[7]={L"FM",L"AM",L"CD",L"USB",L"iPod",L"Bluetooth",L"AUX"};return s<7?n[s]:L"?";}
static void src_open(void){
 HANDLE h;if(src_mem)return;
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,0,L"StatusBarSharedMemory");
 if(h){src_mem=(const volatile BYTE*)MapViewOfFile(h,4,0,0,0);if(!src_mem)CloseHandle(h);}
 note(src_mem?L"Radio audio source readable":L"Radio audio source NOT readable");
}

/* ---- Lisa's own commands (found in Lisa.exe, source switching confirmed in the car 2026-12-17: analysis/ZRODLO.md) ----
 * Lisa pauses and plays its players with message 0x8064, wParam (sender << 16) | command (sender 0 = Lisa), sent to
 * their windows: the phone over Bluetooth = HOMER (0x8805 play, 0x8806 pause), the USB stick = MONA (0x71, 0x72).
 * The source: message 0x8062 (0x52, source) to Lisa's screen thread, whose id is at 0x000E16B4 in Lisa; without it,
 * as Bart for Bluetooth (0x8064, 0x0001008F) or as Barney for another source (0x8064, 0x001B0073, source).
 * Lisa's media state byte 0x000E2360: USB bits 0-1, Bluetooth bits 4-5 (1 playing, 2 paused). */
HANDLE OpenProcess(DWORD,BOOL,DWORD);BOOL ReadProcessMemory(HANDLE,const void*,void*,DWORD,DWORD*);
BOOL PostThreadMessageW(DWORD,UINT,WPARAM,LPARAM);DWORD GetWindowThreadProcessId(HWND,DWORD*);
static HWND lisa_w;static DWORD lisa_pid,lisa_mtid,lisa_tid;
static BOOL lisa_read(DWORD addr,void*out,DWORD n){
 HANDLE p;DWORD got=0;BOOL ok;HWND w=FindWindowW(L"LISA",0);
 if(!w)return FALSE;
 if(w!=lisa_w){lisa_w=w;lisa_tid=0;lisa_pid=0;lisa_mtid=GetWindowThreadProcessId(w,&lisa_pid);}
 p=OpenProcess(0,FALSE,lisa_pid);if(!p)p=OpenProcess(0x1F0FFF,FALSE,lisa_pid);
 if(!p)return FALSE;
 ok=ReadProcessMemory(p,(const void*)addr,out,n,&got)&&got==n;CloseHandle(p);return ok;
}
static DWORD lisa_screen_tid(void){
 DWORD v=0;
 if(lisa_tid&&FindWindowW(L"LISA",0)==lisa_w)return lisa_tid;
 if(!lisa_read(0x000E16B4,&v,4))return 0;
 lisa_tid=v&&v!=0xffffffffUL&&v!=lisa_mtid?v:0;
 return lisa_tid;
}
static BOOL set_source(DWORD s){
 DWORD t=lisa_screen_tid();HWND w=FindWindowW(L"LISA",0);BOOL ok=FALSE;WCHAR m[80];
 if(t)ok=PostThreadMessageW(t,0x8062,0x52,s);
 m[0]=0;wcat(m,t?L"Source -> ":L"Source (no screen thread) -> ");wdec(m,s);
 if(!ok&&w){ok=s==5?PostMessageW(w,0x8064,0x0001008FUL,0):PostMessageW(w,0x8064,0x001B0073UL,s);wcat(m,L" as Bart/Barney");}
 wcat(m,ok?L" sent":L" FAILED");note(m);return ok;
}
static HWND find_app(const WCHAR*n){HWND w=FindWindowW(n,0);return w?w:FindWindowW(0,n);}
static void player_cmd(DWORD s,BOOL play){                         /* s 5 = the phone, 3 = the radio's USB player */
 HWND w=find_app(s==5?L"HOMER":L"MONA");DWORD c=s==5?(play?0x8805UL:0x8806UL):(play?0x71UL:0x72UL);BOOL ok=w&&PostMessageW(w,0x8064,c,0);
 WCHAR m[80];m[0]=0;wcat(m,s==5?L"Phone ":L"USB player ");wcat(m,play?L"play":L"pause");wcat(m,ok?L" sent":L" FAILED (no window)");note(m);
}
static int lisa_playing(DWORD s){BYTE b;if(!lisa_read(0x000E2360,&b,1))return -1;return ((b>>(s==5?4:0))&3)==1;}
/* one source at a time (own_tick below): mix_on = both on purpose; own = we took the sound; want_src = our switch */
static BOOL mix_on,own,own_switched,own_fail;static int own_was;
static DWORD own_prev=99,own_paused,want_src=99,want_t,again_t;
static void set_mix(BOOL on);

/* ================= playing ================= */
static void save_state(void);
static void set_next(void){
 DWORD nx;
 n_ok=0;
 if(!q_n)return;
 if(repeat==2)nx=q_pos;else if(q_pos+1<q_n)nx=q_pos+1;else if(repeat==1)nx=0;else return;
 wncpy(n_path,q_path(q_order[nx]),MAX_PATH);n_gen++;n_ok=1;
}
static void order_play(DWORD pos,DWORD ms){
 if(!q_n)return;
 if(pos>=q_n)pos=0;
 q_pos=pos;n_ok=0;wncpy(o_path,q_path(q_order[pos]),MAX_PATH);o_pos=ms;o_kind=1;
 o_pause=playing_wanted&&!auto_paused?0:1;o_seq++;set_next();
 note2(L"Play:",o_path);
}
static void play_index(DWORD pos,DWORD ms){playing_wanted=TRUE;auto_paused=FALSE;bad_run=0;order_play(pos,ms);}
static void toggle_pause(void){
 if(!q_n)return;
 if(e_state==E_IDLE){play_index(q_pos,0);return;}
 playing_wanted=!playing_wanted;auto_paused=FALSE;o_pause=playing_wanted?0:1;
 note(playing_wanted?L"Resume (user)":L"Pause (user)");if(!playing_wanted)save_state();
}
static void step_track(int dir){
 if(!q_n)return;
 if(dir<0&&e_pos_ms>3000){play_index(q_pos,0);return;}
 if(dir<0)play_index(q_pos?q_pos-1:q_n-1,0);else play_index(q_pos+1<q_n?q_pos+1:0,0);
}
/* New queue from a folder (all below it), starting with the file "first" (full path) or the first one. */
static BOOL queue_from(const WCHAR*dir,const WCHAR*first,BOOL shuf){
 DWORD i,f=0;
 if(!q_init()){note(L"No memory for the queue");return FALSE;}
 q_clear();q_add_dir(dir,0);wncpy(q_root,dir,MAX_PATH);
 {WCHAR s[80];s[0]=0;wcat(s,L"Queue: files ");wdec(s,q_n);note2(s,dir);}
 if(!q_n)return FALSE;
 if(first)for(i=0;i<q_n;i++)if(wnat(q_path(i),first)==0){f=i;break;}
 if(shuf&&!first)f=rnd_state%q_n;
 shuffle=shuf;q_shuffle(shuf,f);
 for(i=0;i<q_n;i++)if(q_order[i]==f){q_pos=i;break;}
 q_valid=1;return TRUE;
}
static void set_shuffle(BOOL on){
 DWORD cur,i;if(!q_n){shuffle=on;return;}
 cur=q_order[q_pos];shuffle=on;q_shuffle(on,cur);
 for(i=0;i<q_n;i++)if(q_order[i]==cur){q_pos=i;break;}
 set_next();
}
static void on_track(DWORD what,DWORD seq){
 if(seq!=o_seq)return;                                            /* about an order already replaced */
 if(what==1){q_pos=repeat==2?q_pos:(q_pos+1<q_n?q_pos+1:0);bad_run=0;set_next();note2(L"Next:",q_path(q_order[q_pos]));save_state();}
 else if(what==2){note(L"End of the queue");playing_wanted=FALSE;}
 else if(what==3||what==4){
  if(what==4)q_pos=q_pos+1<q_n?q_pos+1:0;
  if(++bad_run>=q_n||bad_run>50){note(L"Nothing playable in the queue");playing_wanted=FALSE;return;}
  order_play(q_pos+1<q_n?q_pos+1:0,0);
 }
 InvalidateRect(wnd,0,FALSE);
}

/* ---- remembered between starts: \Storage Card\HyundaiMuzyka\stan.txt (UTF-16 lines) ---- */
static void save_state(void){
 WCHAR s[3*MAX_PATH+80];HANDLE h;DWORD w;
 if(!q_n)return;
 s[0]=0xfeff;s[1]=0;wcat(s,L"MUZYKA1\r\n");wcat(s,q_root);wcat(s,L"\r\n");wcat(s,q_path(q_order[q_pos]));wcat(s,L"\r\n");
 wdec(s,e_pos_ms);wcat(s,L"\r\n");wdec(s,shuffle?1:0);wcat(s,L"\r\n");wdec(s,repeat);wcat(s,L"\r\n");
 h=CreateFileW(MUZ_DIR L"\\stan.tmp",GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(h==INVALID_HANDLE_VALUE)return;
 WriteFile(h,s,wlen(s)*2,&w,0);CloseHandle(h);
 DeleteFileW(MUZ_DIR L"\\stan.txt");MoveFileW(MUZ_DIR L"\\stan.tmp",MUZ_DIR L"\\stan.txt");
 last_pos_saved=e_pos_ms;
}
static DWORD wnum(const WCHAR*s){DWORD n=0;while(*s>=L'0'&&*s<=L'9')n=n*10+(DWORD)(*s++-L'0');return n;}
static void load_state(void){
 static WCHAR b[3*MAX_PATH+80];WCHAR*line[6];DWORD n=0,i,k=0;HANDLE h=CreateFileW(MUZ_DIR L"\\stan.txt",GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
 if(h==INVALID_HANDLE_VALUE)return;
 ReadFile(h,b,sizeof(b)-2,&n,0);CloseHandle(h);b[n/2]=0;
 for(i=0;b[i]&&k<6;){while(b[i]==0xfeff||b[i]==L'\r'||b[i]==L'\n')i++;if(!b[i])break;line[k++]=b+i;while(b[i]&&b[i]!=L'\r'&&b[i]!=L'\n')i++;if(b[i])b[i++]=0;}
 if(k<6||wnat(line[0],L"MUZYKA1"))return;
 repeat=wnum(line[5]);if(repeat>2)repeat=1;
 if(!exists(line[1])||!queue_from(line[1],line[2],wnum(line[4])!=0))return;
 if(wnat(q_path(q_order[q_pos]),line[2])!=0)return;
 playing_wanted=FALSE;order_play(q_pos,wnum(line[3]));                /* ready where it stopped, paused */
 note(L"Resumed the remembered queue (paused)");screen=S_NOW;
}

/* ================= copying from the stick ================= */
static volatile DWORD c_busy,c_stop,c_result,c_files,c_total,c_skipped,c_failed,c_kb,c_kb_total,c_t0;
static WCHAR c_now[MAX_PATH];static BYTE c_buf[65536];
enum {C_NONE,C_RUN,C_OK,C_STOPPED,C_FULL,C_ERROR,C_NOSTICK};
static DWORD file_size_of(const WCHAR*p){HANDLE h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);DWORD s;if(h==INVALID_HANDLE_VALUE)return 0xffffffffUL;s=GetFileSize(h,0);CloseHandle(h);return s;}
static BOOL c_file(const WCHAR*src,const WCHAR*dst,DWORD size){
 WCHAR tmp[MAX_PATH+8];HANDLE a,b;DWORD n,w,done=0;BOOL ok=TRUE;
 wcpy(tmp,dst);wcat(tmp,L".tmp");
 a=CreateFileW(src,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(a==INVALID_HANDLE_VALUE)return FALSE;
 b=CreateFileW(tmp,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(b==INVALID_HANDLE_VALUE){CloseHandle(a);return FALSE;}
 while(ok&&!c_stop){n=0;if(!ReadFile(a,c_buf,sizeof(c_buf),&n,0)){ok=FALSE;break;}if(!n)break;
  if(!WriteFile(b,c_buf,n,&w,0)||w!=n){ok=FALSE;break;}done+=n;c_kb+=n>>10;}
 CloseHandle(a);CloseHandle(b);
 if(!ok||c_stop||done!=size){DeleteFileW(tmp);return FALSE;}
 DeleteFileW(dst);if(!MoveFileW(tmp,dst)){DeleteFileW(tmp);return FALSE;}
 return TRUE;
}
/* pass 0: count what is new; pass 1: copy it. A file is new when the card has no file of that name and size. */
static void c_walk(const WCHAR*src,const WCHAR*dst,int pass,DWORD depth){
 WCHAR p[MAX_PATH+4],a[MAX_PATH+4],b[MAX_PATH+4];WIN32_FIND_DATAW f;HANDLE h;
 if(depth>8||c_stop||wlen(src)>MAX_PATH-8||wlen(dst)>MAX_PATH-8)return;
 if(pass)CreateDirectoryW(dst,0);
 p[0]=0;wcat(p,src);wcat(p,L"\\*");h=FindFirstFileW(p,&f);if(h==INVALID_HANDLE_VALUE)return;
 do{
  BOOL d=(f.dwFileAttributes&0x10)!=0;
  if(f.cFileName[0]==L'.'||(f.dwFileAttributes&0x2))continue;
  if(!d&&!is_mp3(f.cFileName))continue;
  if(wlen(src)+wlen(f.cFileName)+2>=MAX_PATH||wlen(dst)+wlen(f.cFileName)+6>=MAX_PATH)continue;
  a[0]=0;wcat(a,src);wcat(a,L"\\");wcat(a,f.cFileName);b[0]=0;wcat(b,dst);wcat(b,L"\\");wcat(b,f.cFileName);
  if(d){c_walk(a,b,pass,depth+1);continue;}
  if(file_size_of(b)==f.nFileSizeLow){if(!pass)c_skipped++;continue;}
  if(!pass){c_total++;c_kb_total+=f.nFileSizeLow>>10;continue;}
  if(free_mb(card_root())<(f.nFileSizeLow>>20)+150){c_result=C_FULL;c_stop=1;break;}
  wncpy(c_now,f.cFileName,MAX_PATH);
  if(c_file(a,b,f.nFileSizeLow))c_files++;else if(!c_stop){c_failed++;note2(L"Copy FAILED:",b);}
 }while(!c_stop&&FindNextFileW(h,&f));
 FindClose(h);
}
static DWORD c_thread(void*arg){
 WCHAR dst[MAX_PATH];(void)arg;
 dst[0]=0;wcat(dst,card_root());wcat(dst,L"\\Muzyka");
 c_files=c_total=c_skipped=c_failed=c_kb=c_kb_total=0;c_now[0]=0;c_t0=GetTickCount();
 if(!exists(STICK_MUSIC)){c_result=C_NOSTICK;c_busy=0;return 0;}
 c_walk(STICK_MUSIC,dst,0,0);
 {WCHAR s[120];s[0]=0;wcat(s,L"Copy: new files ");wdec(s,c_total);wcat(s,L", KB ");wdec(s,c_kb_total);wcat(s,L", already there ");wdec(s,c_skipped);wcat(s,L", free MB ");wdec(s,free_mb(card_root()));note(s);}
 if(c_total)c_walk(STICK_MUSIC,dst,1,0);
 if(c_result==C_RUN)c_result=c_stop?C_STOPPED:c_failed?C_ERROR:C_OK;
 {WCHAR s[120];s[0]=0;wcat(s,L"Copy end: result ");wdec(s,c_result);wcat(s,L", copied ");wdec(s,c_files);wcat(s,L", failed ");wdec(s,c_failed);wcat(s,L", s ");wdec(s,(GetTickCount()-c_t0)/1000);note(s);}
 c_busy=0;if(wnd)PostMessageW(wnd,WM_APP+2,0,0);
 return 0;
}
static void copy_start(void){
 HANDLE t;
 if(c_busy)return;
 c_busy=1;c_stop=0;c_result=C_RUN;screen=S_COPY;note(L"Copy from the stick: start");
 t=CreateThread(0,0,c_thread,0,0,0);if(t)CloseHandle(t);else{c_busy=0;c_result=C_ERROR;}
}

/* ================= screens ================= */
#define ROWS 5
#define ROWH 66
#define ROW_Y 68
/* The same places as in the launcher: "Back" in the left corner, one more button in the right one. */
static const RECT b_left={20,10,206,58},b_right={610,10,780,58},b_sup={710,68,780,214},b_sdn={710,246,780,392},b_a={20,404,395,470},b_b={405,404,780,470},
 r_bar={20,262,780,286},b_shuf={20,322,130,418},b_prev={140,322,290,418},b_play={300,322,500,418},b_next={510,322,660,418},b_rep={670,322,780,418},
 b_snd={20,428,395,472},b_hide={405,428,780,472},b_cstop={300,396,500,460};
/* rows of the library screen */
static DWORD n_rows,row_kind[ENT_MAX+8],row_ref[ENT_MAX+8];   /* kind 0 place, 1 folder, 2 file, 3 copy from the stick */
static void rows_build(void){
 DWORD i;n_rows=0;
 if(!cur_dir[0]){
  for(i=0;i<COUNT(places);i++)if(exists(places[i].path)){row_kind[n_rows]=0;row_ref[n_rows++]=i;}
  if(exists(STICK_MUSIC)){row_kind[n_rows]=3;row_ref[n_rows++]=0;}
  return;
 }
 lib_list(cur_dir);
 for(i=0;i<n_ents;i++){row_kind[n_rows]=ents[i].dir?1:2;row_ref[n_rows++]=i;}
}
static void open_dir(const WCHAR*d){wncpy(cur_dir,d,MAX_PATH);top_row=0;rows_build();screen=S_LIB;InvalidateRect(wnd,0,FALSE);}
static void dir_up(void){
 DWORD i,k=0,j;
 for(j=0;j<COUNT(places);j++)if(wnat(cur_dir,places[j].path)==0){open_dir(L"");return;}
 for(i=0;cur_dir[i];i++)if(cur_dir[i]==L'\\')k=i;
 if(k){WCHAR d[MAX_PATH];wncpy(d,cur_dir,MAX_PATH);d[k]=0;open_dir(d);}else open_dir(L"");
}
static void row_path(DWORD r,WCHAR*out){out[0]=0;wcat(out,cur_dir);wcat(out,L"\\");if(wlen(out)+wlen(pool+ents[row_ref[r]].name)<MAX_PATH)wcat(out,pool+ents[row_ref[r]].name);}
static const WCHAR*dir_name(const WCHAR*d){const WCHAR*b=d;DWORD i;for(i=0;d[i];i++)if(d[i]==L'\\')b=d+i+1;return b;}
static const WCHAR*dir_name_parent(const WCHAR*p){                  /* the folder a file is in, for a file without tags */
 static WCHAR d[MAX_PATH];DWORD i,k=0;wncpy(d,p,MAX_PATH);for(i=0;d[i];i++)if(d[i]==L'\\')k=i;d[k]=0;return dir_name(d);
}
/* free MB on the card a place is on (\\Storage Card4\\Muzyka -> \\Storage Card4) */
static DWORD place_free(DWORD i){WCHAR r[40];DWORD k;wncpy(r,places[i].path,40);for(k=1;r[k]&&r[k]!=L'\\';k++);r[k]=0;return free_mb(r);}

/* A button with an icon and a text next to it. */
static void ibtn(const RECT*r,const BYTE*ico,DWORD me,int kind){ui_tile(r,me,kind,2);ui_icon(r->left+14,(r->top+r->bottom)/2-16,ico,1,me,kind);}
static void itxt(HDC dc,const RECT*r,const WCHAR*s,BOOL dark){txt(dc,r->left+46,r->top,r->right-6,r->bottom,s,F_MID,dark?DARK:WHITE,1);}
static void paint_lib(HDC dc,DWORD me){
 DWORD i;RECT r;WCHAR s[MAX_PATH+40];BOOL more=n_rows>ROWS;
 LONG maxtop=more?(LONG)n_rows-ROWS:0,right=more?700:780;if(top_row>maxtop)top_row=maxtop;if(top_row<0)top_row=0;
 ibtn(&b_left,ico_back,me,0);if(q_n)ibtn(&b_right,ico_note,me,0);
 if(more){ui_tile(&b_sup,me,0,2);ui_tile(&b_sdn,me,0,2);ui_icon(713,109,ico_up,0,me,0);ui_icon(713,287,ico_down,0,me,0);}
 if(n_rows){ibtn(&b_a,ico_play,me,0);ibtn(&b_b,ico_shuffle,me,0);}
 for(i=0;i<ROWS&&top_row+(LONG)i<(LONG)n_rows;i++){
  DWORD k=top_row+i,w=row_kind[k];BOOL hl=FALSE;
  r.left=20;r.right=right;r.top=ROW_Y+(LONG)i*ROWH;r.bottom=r.top+ROWH-6;
  if(w==2&&q_n){row_path(k,s);hl=wnat(s,q_path(q_order[q_pos]))==0;}
  ibtn(&r,w==0?(places[row_ref[k]].path[1]==L'S'?ico_card:ico_stick):w==1?ico_folder:w==3?ico_copy:ico_note,me,hl?1:0);
 }
 ui_show(dc);
 itxt(dc,&b_left,TR(L"Wroc",L"Back"),FALSE);if(q_n)itxt(dc,&b_right,TR(L"Teraz gra",L"Playing"),FALSE);
 txt(dc,200,10,600,58,cur_dir[0]?dir_name(cur_dir):TR(L"Muzyka",L"Music"),F_BIG,WHITE,1);
 if(n_rows){itxt(dc,&b_a,cur_dir[0]?TR(L"Graj folder",L"Play folder"):TR(L"Graj wszystko",L"Play everything"),FALSE);itxt(dc,&b_b,cur_dir[0]?TR(L"Folder losowo",L"Folder shuffled"):TR(L"Wszystko losowo",L"All shuffled"),FALSE);}
 else txt(dc,20,ROW_Y+ROWH,780,ROW_Y+4*ROWH,cur_dir[0]?TR(L"Ten folder nie ma plikow MP3.",L"No MP3 files in this folder."):
  TR(L"Brak muzyki. Utworz na pendrivie folder Muzyka z plikami MP3,\r\nwloz pendrive do USB radia i wroc tutaj.",L"No music. Make a folder Muzyka with MP3 files on a USB stick,\r\nplug it into the radio's USB port and come back here."),F_MID,WHITE,0x11);
 for(i=0;i<ROWS&&top_row+(LONG)i<(LONG)n_rows;i++){
  DWORD k=top_row+i;LONG y=ROW_Y+(LONG)i*ROWH;BOOL hl=FALSE;
  s[0]=0;
  if(row_kind[k]==0){wcat(s,TR(places[row_ref[k]].pl,places[row_ref[k]].en));
   if(places[row_ref[k]].path[1]==L'S'){WCHAR m[40];DWORD f=place_free(row_ref[k]);m[0]=0;wcat(m,TR(L"wolne ",L"free "));wdec(m,f/1024);wcat(m,L",");wdec(m,f%1024*10/1024);wcat(m,L" GB");txt(dc,right-280,y,right-16,y+ROWH-6,m,F_SMALL,WHITE,2);}}
  else if(row_kind[k]==3)wcat(s,TR(L"Kopiuj nowa muzyke z pendrive'a na karte",L"Copy new music from the stick to the card"));
  else if(row_kind[k]==1)wcat(s,pool+ents[row_ref[k]].name);
  else{WCHAR p[MAX_PATH];file_title(pool+ents[row_ref[k]].name,s,MAX_PATH);if(q_n){row_path(k,p);hl=wnat(p,q_path(q_order[q_pos]))==0;}}
  txt(dc,80,y,row_kind[k]==0?right-290:right-16,y+ROWH-6,s,F_MID,hl?DARK:WHITE,0);
 }
 if(more){s[0]=0;wdec(s,top_row+ROWS<(LONG)n_rows?top_row+ROWS:n_rows);wcat(s,L" / ");wdec(s,n_rows);txt(dc,704,214,786,246,s,F_SMALL,WHITE,1);}
}
static void paint_now(HDC dc,DWORD me){
 WCHAR s[300];RECT f=r_bar;DWORD len=e_len_ms?e_len_ms:now_ti.len_ms,pos=e_pos_ms;DWORD col=AMBER;
 BOOL wrong_src=src_now<=6&&src_now!=5&&src_now!=3;               /* our sound is heard on Bluetooth and USB */
 ibtn(&b_left,ico_list,me,0);ibtn(&b_right,ico_home,me,0);ui_tile(&r_bar,me,0,2);
 if(len&&pos){f.right=f.left+(LONG)muldiv(pos>len?len:pos,(DWORD)(r_bar.right-r_bar.left),len);if(f.right>f.left+4)ui_tile(&f,me,1,0);}
 ui_tile(&b_prev,me,0,2);ui_tile(&b_play,me,1,2);ui_tile(&b_next,me,0,2);ui_tile(&b_shuf,me,shuffle?1:0,2);ui_tile(&b_rep,me,repeat?1:0,2);
 ui_icon(183,338,ico_prev,0,me,0);ui_icon(368,338,e_state==E_PLAY&&!o_pause?ico_pause:ico_play,0,me,1);ui_icon(553,338,ico_next,0,me,0);
 ui_icon(59,336,ico_shuffle,1,me,shuffle?1:0);ui_icon(709,336,ico_repeat,1,me,repeat?1:0);
 ibtn(&b_snd,ico_speaker,me,0);ibtn(&b_hide,ico_radio,me,0);
 ui_show(dc);
 itxt(dc,&b_left,TR(L"Biblioteka",L"Library"),FALSE);itxt(dc,&b_right,L"Menu",FALSE);
 if(!q_n)txt(dc,40,110,760,220,TR(L"Nic nie gra. Wybierz muzyke w Bibliotece.",L"Nothing is playing. Choose music in the Library."),F_MID,WHITE,1);
 else{
  s[0]=0;wcat(s,TR(L"Utwor ",L"Track "));wdec(s,q_pos+1);wcat(s,TR(L" z ",L" of "));wdec(s,q_n);txt(dc,200,10,600,58,s,F_MID,WHITE,1);
  if(now_ti.title[0])wncpy(s,now_ti.title,300);else file_title(now_path,s,300);
  txt(dc,30,76,770,152,s,F_BIG,WHITE,0x11);
  txt(dc,30,154,770,184,now_ti.artist[0]?now_ti.artist:dir_name_parent(now_path),F_MID,WHITE,1);
  if(now_ti.album[0])txt(dc,30,186,770,212,now_ti.album,F_SMALL,WHITE,1);
 }
 s[0]=0;
 if(!mix_on&&own&&want_src!=99){wcat(s,TR(L"Przelaczam radio na ",L"Switching the radio to "));wcat(s,src_name(want_src));wcat(s,L"...");}
 else if(!mix_on&&own_fail&&wrong_src)wcat(s,TR(L"Nie udalo sie przelaczyc radia. Wybierz MEDIA - muzyka Bluetooth.",L"Could not switch the radio. Choose MEDIA - Bluetooth audio."));
 else if(wrong_src){wcat(s,TR(L"Radio gra teraz: ",L"The radio plays: "));wcat(s,src_name(src_now));
  wcat(s,mix_on?TR(L". Aby slyszec: MEDIA - muzyka Bluetooth.",L". To hear it: MEDIA - Bluetooth audio."):TR(L". Nacisnij Graj - przelacze na Bluetooth.",L". Press Play - I switch to Bluetooth."));}
 else if(mix_on){wcat(s,TR(L"Miks: gra razem z innymi zrodlami.",L"Mix: plays together with the other sources."));col=WHITE;}
 if(s[0])txt(dc,10,222,790,254,s,F_SMALL,col,1);
 s[0]=0;ms_text(s,pos);txt(dc,24,289,300,317,s,F_SMALL,WHITE,0);
 s[0]=0;if(len)ms_text(s,len);txt(dc,500,289,776,317,s,F_SMALL,WHITE,2);
 txt(dc,b_shuf.left,378,b_shuf.right,410,TR(L"Losowo",L"Shuffle"),F_SMALL,shuffle?DARK:WHITE,1);
 txt(dc,b_rep.left,378,b_rep.right,410,repeat==1?TR(L"Wszystko",L"Repeat all"):repeat==2?TR(L"Ten utwor",L"This track"):TR(L"Powtarzaj",L"Repeat"),F_SMALL,repeat?DARK:WHITE,1);
 itxt(dc,&b_snd,TR(L"Dzwiek",L"Sound"),FALSE);itxt(dc,&b_hide,TR(L"Wroc do radia",L"Back to the radio"),FALSE);
}
static void paint_copy(HDC dc,DWORD me){
 WCHAR s[200];RECT f=r_bar;DWORD el=(GetTickCount()-c_t0)/1000;
 ui_tile(&r_bar,me,0,2);if(c_kb_total){f.right=f.left+(LONG)muldiv(c_kb>c_kb_total?c_kb_total:c_kb,(DWORD)(r_bar.right-r_bar.left),c_kb_total);if(f.right>f.left+4)ui_tile(&f,me,1,0);}
 ui_tile(&b_cstop,me,0,2);ui_show(dc);
 txt(dc,20,10,780,58,TR(L"Kopiowanie muzyki z pendrive'a",L"Copying music from the stick"),F_BIG,WHITE,1);
 s[0]=0;
 switch(c_result){
  case C_RUN:if(!c_kb_total&&!c_files)wcat(s,TR(L"Sprawdzam, co jest nowe...",L"Looking for new files..."));
   else{wcat(s,TR(L"Plik ",L"File "));wdec(s,c_files+c_failed+1);wcat(s,TR(L" z ",L" of "));wdec(s,c_total);wcat(s,L"   ");wdec(s,c_kb>>10);wcat(s,L" / ");wdec(s,c_kb_total>>10);wcat(s,L" MB");
    if(el>3&&c_kb){DWORD left=muldiv(c_kb_total-c_kb>c_kb_total?0:c_kb_total-c_kb,el,c_kb);wcat(s,TR(L"   zostalo ok. ",L"   about "));wdec(s,left/60+1);wcat(s,TR(L" min",L" min left"));}}
   break;
  case C_OK:wcat(s,TR(L"Gotowe. Skopiowano plikow: ",L"Done. Files copied: "));wdec(s,c_files);if(c_skipped){wcat(s,TR(L", juz byly: ",L", already there: "));wdec(s,c_skipped);}break;
  case C_STOPPED:wcat(s,TR(L"Przerwano. Skopiowane pliki zostaja na karcie.",L"Stopped. The files copied so far stay on the card."));break;
  case C_FULL:wcat(s,TR(L"Brak miejsca na karcie radia. Skopiowano: ",L"The radio card is full. Copied: "));wdec(s,c_files);break;
  case C_NOSTICK:wcat(s,TR(L"Brak folderu Muzyka na pendrivie.",L"No Muzyka folder on the stick."));break;
  default:wcat(s,TR(L"Bledy przy kopiowaniu: ",L"Copy errors: "));wdec(s,c_failed);wcat(s,TR(L" (szczegoly w muzyka_log.txt)",L" (see muzyka_log.txt)"));
 }
 txt(dc,20,116,780,196,s,F_MID,WHITE,0x11);
 if(c_result==C_RUN&&c_now[0])txt(dc,20,206,780,250,c_now,F_SMALL,WHITE,1);
 s[0]=0;wcat(s,TR(L"Wolne na karcie: ",L"Free on the card: "));wdec(s,free_mb(card_root()));wcat(s,L" MB");txt(dc,20,306,780,340,s,F_SMALL,WHITE,1);
 btxt(dc,&b_cstop,c_busy?TR(L"Przerwij",L"Stop"):TR(L"Gotowe",L"Done"),F_MID,FALSE);
}
/* Drawn into a picture in memory and put on the screen at once: drawn straight on the screen, the background went up
 * first and the texts after it, so they flickered at every refresh (2 a second on Now playing; car 2026-12-19). */
HDC CreateCompatibleDC(HDC);HANDLE CreateCompatibleBitmap(HDC,int,int);BOOL BitBlt(HDC,int,int,int,int,HDC,int,int,DWORD);
static HDC mem_dc;
static void paint(void){
 PAINTSTRUCT ps;HDC dc=BeginPaint(wnd,&ps),d;DWORD me;
 if(!mem_dc){HANDLE b=CreateCompatibleBitmap(dc,800,480);mem_dc=b?CreateCompatibleDC(dc):0;
  if(mem_dc)SelectObject(mem_dc,b);note(mem_dc?L"Drawing through a memory picture":L"Memory picture FAILED: drawing on the screen");if(!mem_dc)mem_dc=(HDC)1;}
 d=mem_dc!=(HDC)1?mem_dc:dc;
 SetBkMode(d,1);font_note(d);ui_begin();me=ui_slot(ui_look);
 if(screen==S_NOW)paint_now(d,me);else if(screen==S_COPY)paint_copy(d,me);else paint_lib(d,me);
 if(d!=dc)BitBlt(dc,0,0,800,480,d,0,0,0x00CC0020UL);                /* SRCCOPY */
 EndPaint(wnd,&ps);
}

/* ================= touch ================= */
static LONG down_y,down_top;static BOOL down,dragging;
static void click(LONG x,LONG y){
 if(screen==S_COPY){if(inr(&b_cstop,x,y)){if(c_busy){c_stop=1;note(L"Copy: stopped by the user");}else open_dir(L"");}return;}
 if(screen==S_NOW){
  if(inr(&b_left,x,y)){if(!cur_dir[0]&&q_root[0])open_dir(q_root);else{rows_build();screen=S_LIB;}}
  else if(inr(&b_right,x,y)){muz->req_menu++;note(L"Menu (launcher)");}
  else if(inr(&b_snd,x,y)){muz->req_sound++;note(L"Sound screen (launcher)");}
  else if(inr(&b_play,x,y))toggle_pause();
  else if(inr(&b_prev,x,y))step_track(-1);
  else if(inr(&b_next,x,y))step_track(1);
  else if(inr(&b_shuf,x,y)){set_shuffle(!shuffle);note(shuffle?L"Shuffle on":L"Shuffle off");}
  else if(inr(&b_rep,x,y)){repeat=(repeat+1)%3;set_next();noten(L"Repeat ",repeat);}
  else if(inr(&b_hide,x,y)){muz->req_hide++;note(L"Hide (back to the radio)");save_state();}
  else if(y>=r_bar.top-14&&y<r_bar.bottom+14&&x>=r_bar.left&&x<r_bar.right&&e_len_ms&&q_n){   /* jump */
   DWORD ms=muldiv((DWORD)(x-r_bar.left),e_len_ms,(DWORD)(r_bar.right-r_bar.left));playing_wanted=playing_wanted||e_state==E_IDLE;order_play(q_pos,ms);noten(L"Jump to ms ",ms);}
  InvalidateRect(wnd,0,FALSE);return;
 }
 if(inr(&b_left,x,y)){if(cur_dir[0])dir_up();else{muz->req_menu++;note(L"Menu (launcher)");}return;}
 if(inr(&b_right,x,y)){if(q_n){screen=S_NOW;InvalidateRect(wnd,0,FALSE);}return;}
 if(n_rows>ROWS&&inr(&b_sup,x,y)){top_row-=ROWS-1;InvalidateRect(wnd,0,FALSE);return;}
 if(n_rows>ROWS&&inr(&b_sdn,x,y)){top_row+=ROWS-1;InvalidateRect(wnd,0,FALSE);return;}
 if(n_rows&&(inr(&b_a,x,y)||inr(&b_b,x,y))){
  BOOL sh=inr(&b_b,x,y);WCHAR d[MAX_PATH];DWORD i;
  if(cur_dir[0])wncpy(d,cur_dir,MAX_PATH);
  else{d[0]=0;for(i=0;i<COUNT(places);i++)if(exists(places[i].path)&&places[i].path[1]==L'S'){wcpy(d,places[i].path);break;}
   if(!d[0]&&exists(STICK_MUSIC))wcpy(d,STICK_MUSIC);}
  if(d[0]&&queue_from(d,0,sh)){play_index(q_pos,0);screen=S_NOW;}
  InvalidateRect(wnd,0,FALSE);return;
 }
 if(y>=ROW_Y&&y<ROW_Y+ROWS*ROWH&&x<(n_rows>ROWS?704:784)){
  DWORD k=(DWORD)(top_row+(y-ROW_Y)/ROWH);WCHAR p[MAX_PATH];
  if(k>=n_rows)return;
  if(row_kind[k]==0)open_dir(places[row_ref[k]].path);
  else if(row_kind[k]==3)copy_start();
  else if(row_kind[k]==1){row_path(k,p);open_dir(p);}
  else{row_path(k,p);if(queue_from(cur_dir,p,shuffle)){play_index(q_pos,0);screen=S_NOW;}}
  InvalidateRect(wnd,0,FALSE);
 }
}

/* ================= timers ================= */
static void visibility(void){
 BOOL want=muz->want_visible!=0;
 muz->beat=GetTickCount();muz->playing=e_state==E_PLAY&&!o_pause;
 if(want==shown)return;
 shown=want;
 if(want){ShowWindow(wnd,5);SetWindowPos(wnd,(HWND)-1,0,0,800,480,0x40);SetForegroundWindow(wnd);if(screen==S_LIB)rows_build();InvalidateRect(wnd,0,FALSE);}
 else ShowWindow(wnd,0);
 note(want?L"Shown":L"Hidden");
}
/* ---- one source at a time ----
 * own: our music has the sound. Taking it pauses the phone (source Bluetooth) or the radio's USB player (source USB),
 * or switches the radio to Bluetooth (then USB) and pauses what Lisa starts there. Paused by the user and hidden:
 * the source we switched from comes back, or the player we paused plays again (if it was playing).
 * A source chosen on the radio by hand pauses our music and gives up the sound as it is. Mix: none of this. */
static void silence(DWORD s){
 own_paused=s;own_was=own_switched?1:lisa_playing(s);
 {WCHAR m[80];m[0]=0;wcat(m,L"Silence source ");wdec(m,s);wcat(m,own_was<0?L", Lisa state unknown":own_was?L", it was playing":L", it was not playing");note(m);}
 player_cmd(s,FALSE);again_t=own_switched?(GetTickCount()|1):0;     /* Lisa starts the player after a switch: again later */
}
static void switch_for_us(DWORD s){own_switched=TRUE;want_src=s;want_t=GetTickCount();if(!set_source(s))want_t-=10000;}
static void release(void){
 own=FALSE;again_t=0;
 if(own_switched){if(own_prev<=6&&own_prev!=src_now){want_src=own_prev;want_t=GetTickCount();noten(L"Give back the sound: source ",own_prev);set_source(own_prev);}}
 else if(own_paused&&own_was!=0){note(L"Give back the sound: the paused player plays again");player_cmd(own_paused,TRUE);}
 own_paused=0;own_switched=FALSE;
}
static void set_mix(BOOL on){
 mix_on=on;auto_paused=FALSE;note(on?L"Mix on":L"Mix off");
 if(on&&own){if(own_paused&&own_was!=0)player_cmd(own_paused,TRUE);own=FALSE;own_paused=0;own_switched=FALSE;want_src=99;again_t=0;}
}
static void own_tick(void){
 DWORD now=GetTickCount();
 if(!own&&want_src!=99&&(src_now==want_src||(LONG)(now-want_t)>4000))want_src=99;     /* our switch back after release */
 if(mix_on||!src_mem)return;
 if(own&&!playing_wanted&&!shown){release();return;}
 if(playing_wanted&&!own&&src_now<=6){
  own=TRUE;own_switched=FALSE;own_fail=FALSE;own_paused=0;own_prev=src_now;again_t=0;want_src=99;
  noten(L"Take the sound, the source was ",src_now);
  if(src_now==5||src_now==3)silence(src_now);else switch_for_us(5);
 }
 if(!own)return;
 if(want_src!=99){
  if(src_now==want_src){want_src=99;silence(src_now);}
  else if((LONG)(GetTickCount()-want_t)>4000){                     /* want_t may be newer than now */
   if(want_src==5&&exists(L"\\MD")){note(L"Bluetooth source not reached: trying USB");switch_for_us(3);}
   else{want_src=99;own_fail=TRUE;note(L"Source switch FAILED");if(shown&&screen==S_NOW)InvalidateRect(wnd,0,FALSE);}
  }
 }
 if(again_t&&(LONG)(GetTickCount()-again_t)>2000){again_t=0;if(own_paused&&src_now==own_paused)player_cmd(own_paused,FALSE);}
}
/* The launcher's sound screen: play, pause without touching the radio's source, mix, volume. */
static DWORD seen_pause,seen_mix;
static void remote(void){
 DWORD g=muz->gain;o_gain=g&&g!=101&&g<=201?(g-1)*256/100+(g==1):0;                        /* 0 % = 1/256: silence, still "set" */
 if(muz->cmd_pause!=seen_pause){
  seen_pause=muz->cmd_pause;note(L"Launcher: another source chosen");
  if(playing_wanted){playing_wanted=FALSE;o_pause=1;save_state();}
  auto_paused=FALSE;own=FALSE;own_paused=0;own_switched=FALSE;want_src=99;again_t=0;if(shown)InvalidateRect(wnd,0,FALSE);}
 if(muz->cmd_play!=muz->done_play){muz->done_play=muz->cmd_play;note(L"Launcher: play");if(!playing_wanted)toggle_pause();if(shown)InvalidateRect(wnd,0,FALSE);}
 if((muz->mix!=0)!=(seen_mix!=0)){seen_mix=muz->mix;if((seen_mix!=0)!=mix_on)set_mix(seen_mix!=0);}
 muz->mixing=mix_on!=0;
}
static void source_poll(void){
 DWORD s,now=GetTickCount();BOOL ours;
 if(!src_mem||now-src_tick<100)return;
 src_tick=now;s=src_mem[0];
 if(s!=src_cand){src_cand=s;src_count=0;return;}
 if(src_count<3){src_count++;return;}
 if(s==src_now||s>6)return;                                       /* traffic info, mute: passing states */
 ours=want_src!=99&&s==want_src;
 {WCHAR t[60];t[0]=0;wcat(t,L"Radio audio source ");wdec(t,src_now);wcat(t,L" -> ");wdec(t,s);wcat(t,ours?L" (ours)":L"");note(t);}
 if(src_now>6){}                                                  /* the first reading */
 else if(mix_on){
  if(src_now==5&&s!=5&&playing_wanted&&!o_pause){o_pause=1;auto_paused=TRUE;note(L"Paused: the radio left the Bluetooth source");}
  if(s==5&&auto_paused){auto_paused=FALSE;if(playing_wanted){o_pause=0;note(L"Resumed: Bluetooth source again");}}
 }
 else if(!ours){
  if(playing_wanted){playing_wanted=FALSE;o_pause=1;note(L"Paused: a source was chosen on the radio");save_state();}
  own=FALSE;own_paused=0;own_switched=FALSE;want_src=99;again_t=0;
 }
 src_now=s;if(shown&&screen==S_NOW)InvalidateRect(wnd,0,FALSE);
}
static volatile DWORD logcopy_busy;
static DWORD logcopy_thread(void*arg){
 (void)arg;
 CreateDirectoryW(L"\\MD\\AndroidAuto\\Raporty",0);CopyFileW(MUZ_DIR L"\\muzyka_log.txt",L"\\MD\\AndroidAuto\\Raporty\\HyundaiMuzyka_log.txt",FALSE);
 logcopy_busy=0;return 0;
}
static void slow_tick(void){
 DWORD now=GetTickCount();
 if(e_path[0]&&wnat(now_path,e_path)!=0){wncpy(now_path,e_path,MAX_PATH);now_ti=e_info;}   /* the engine is on another file: show its facts */
 if(shown&&(screen==S_NOW||screen==S_COPY))InvalidateRect(wnd,0,FALSE);
 if(q_n&&now-last_save>10000&&e_state==E_PLAY&&!o_pause){last_save=now;save_state();}      /* every 10 s while playing */
 if(now-last_logcopy>30000&&!logcopy_busy&&exists(L"\\MD\\AndroidAuto")){      /* the log to the stick of this project, next to the other reports; any other stick stays untouched */
  HANDLE t;last_logcopy=now;logcopy_busy=1;                     /* in its own thread: the screen and touch keep going */
  t=CreateThread(0,0,logcopy_thread,0,0,0);if(t)CloseHandle(t);else logcopy_thread(0);
 }
 if(now-last_perf>60000){
  last_perf=now;
  if(e_audio_ms){WCHAR s[160];s[0]=0;wcat(s,L"Decoding: ");wdec(s,muldiv(e_load_ms,1000,e_audio_ms));wcat(s,L" ms per second of music, worst frame ");wdec(s,e_worst);wcat(s,L" ms, empty queue ");wdec(s,e_underruns);wcat(s,L" times");note(s);
   e_load_ms=e_audio_ms=e_worst=0;}
 }
}
static LRESULT proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_TIMER){if(wp==1){visibility();remote();source_poll();own_tick();}else slow_tick();return 0;}
 if(msg==WM_PAINT){paint();return 0;}
 if(msg==WM_MUZ_TRACK){on_track(wp,(DWORD)lp);return 0;}
 if(msg==WM_APP+2){if(screen==S_LIB)rows_build();InvalidateRect(wnd,0,FALSE);return 0;}
 if(msg==WM_LBUTTONDOWN){down=TRUE;dragging=FALSE;down_y=(short)((DWORD)lp>>16);down_top=top_row;return 0;}
 if(msg==WM_MOUSEMOVE&&down&&screen==S_LIB){
  LONG y=(short)((DWORD)lp>>16),dy=y-down_y;
  if(dragging||dy>25||dy<-25){LONG t=down_top-dy/ROWH;dragging=TRUE;if(t!=top_row){top_row=t;InvalidateRect(wnd,0,FALSE);}}
  return 0;}
 if(msg==WM_LBUTTONUP){BOOL d=dragging;down=FALSE;dragging=FALSE;if(!d&&shown)click((short)(lp&0xffff),(short)((DWORD)lp>>16));return 0;}
 if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(w,msg,wp,lp);
}
void WINAPI DiagEntry(void){
 WNDCLASS wc;MSG m;HANDLE h,t;
 if(FindWindowW(MUZ_CLASS,0)){ExitProcess(0);return;}
 CreateDirectoryW(MUZ_DIR,0);log_open(MUZ_DIR L"\\muzyka_log.txt");note(L"=== HyundaiMuzyka 1 start");
 en=exists(L"\\Storage Card\\HyundaiNav\\english.txt");
 h=CreateFileMappingW(INVALID_HANDLE_VALUE,0,4,0,sizeof(MUZCTL),MUZCTL_NAME);muz=h?(MUZCTL*)MapViewOfFile(h,2,0,0,0):0;
 if(!muz){muz=&muz_dummy;muz->want_visible=1;note(L"Shared memory failed: shown at once");}
 if(muz->magic!=MUZCTL_MAGIC){muz->magic=MUZCTL_MAGIC;}
 if(!FindWindowW(L"LGENavi",0))muz->want_visible=1;                     /* started by hand, no launcher */
 seen_pause=muz->cmd_pause;
 fonts();src_open();q_init();rnd_state^=GetTickCount();
 memset(&wc,0,sizeof(wc));wc.proc=proc;wc.instance=GetModuleHandleW(0);wc.name=MUZ_CLASS;
 if(!RegisterClassW(&wc)){note(L"RegisterClass failed");ExitProcess(1);return;}
 wnd=CreateWindowExW(8,MUZ_CLASS,L"Muzyka",WS_POPUP,0,0,800,480,0,0,wc.instance,0);         /* WS_EX_TOPMOST */
 if(!wnd){note(L"CreateWindow failed");ExitProcess(1);return;}
 e_wnd=wnd;
 t=CreateThread(0,0,e_thread,0,0,0);
 if(!t){note(L"Engine thread FAILED");ExitProcess(1);return;}
 SetThreadPriority(t,CE_PRIO_ABOVE_NORMAL);CloseHandle(t);
 load_state();rows_build();
 SetTimer(wnd,1,40,0);SetTimer(wnd,2,500,0);
 while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 o_quit=1;save_state();note(L"=== HyundaiMuzyka end");ExitProcess(0);
}
