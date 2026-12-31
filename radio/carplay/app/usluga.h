/* ---- usluga: HyundaiCarPlay.exe car, uruchamiana przez starter radia (przycisk MAP) i dzialajaca do wylaczenia radia ----
 * Stan i zadania ida przez NAVCTL pod nazwa CP_CTL_NAME (jak w Android Auto): starter pisze want_visible, cmd_end, cmd_start i audio_mode,
 * usluga state, detail, player i beat. Odtwarzacz istnieje tylko wtedy, gdy obraz ma byc widoczny; sesja i dzwiek trwaja dalej. */
#define CAR_LOG DIR L"\\CarPlay-raport"
static void car_state(DWORD a,DWORD d){if(cc->state!=a||cc->detail!=d){at();s("stan dla startera ");u(a);s("/");u(d);nl();}cc->detail=d;cc->state=a;cc->beat=GetTickCount();}
static void car_name(WCHAR*w,DWORD i){w[0]=0;wcat(w,CAR_LOG);if(i){wcat(w,L"-");wnum(w,i);}wcat(w,L".txt");}
/* Raport na kazde podlaczenie telefonu; trzy poprzednie zostaja. */
static void car_log(void){
 WCHAR a[80],b[80];DWORD i;bflush();if(rep!=INVALID_HANDLE_VALUE)CloseHandle(rep);
 car_name(b,3);DeleteFileW(b);for(i=3;i>0;i--){car_name(a,i-1);car_name(b,i);MoveFileW(a,b);}
 car_name(a,0);rep=CreateFileW(a,GENERIC_WRITE,FILE_SHARE_READ,0,2,FILE_ATTRIBUTE_NORMAL,0);rep_n=0;s("HyundaiCarPlay 0.8, raport uslugi CarPlay");nl();
}
/* Kopia pliku, ktory inny program ma wlasnie otwarty do zapisu (CopyFileW by go nie otworzyl). */
static BOOL car_copy_open(const WCHAR*a,const WCHAR*b){
 static BYTE q[8192];HANDLE x=CreateFileW(a,0x80000000UL,3,0,3,FILE_ATTRIBUTE_NORMAL,0),y;DWORD n,w;BOOL ok=TRUE;if(x==INVALID_HANDLE_VALUE)return FALSE;
 y=CreateFileW(b,GENERIC_WRITE,0,0,2,FILE_ATTRIBUTE_NORMAL,0);if(y==INVALID_HANDLE_VALUE){CloseHandle(x);return FALSE;}
 for(;ok;){n=0;ok=ReadFile(x,q,sizeof(q),&n,0);if(!ok||!n)break;w=0;ok=WriteFile(y,q,n,&w,0)&&w==n;}
 CloseHandle(x);CloseHandle(y);return ok;
}
/* Pendrive z folderem AndroidAuto wlozony do dzialajacego radia dostaje raporty sam, bez Go Out, do AndroidAuto\Raporty; raz na wlozenie. Osobny folder, bo obok leza pliki certyfikatu. */
static void car_copy(void){
 static BOOL done;WIN32_FIND_DATAW f;HANDLE x=FindFirstFileW(L"\\*",&f);WCHAR d[MAX_PATH],a[80];DWORD i,n=0,bad=0,k;BOOL here=FALSE;static const WCHAR own[]=L"Storage Card";if(x==INVALID_HANDLE_VALUE)return;
 do{for(i=0;own[i]&&f.cFileName[i]==own[i];i++){}
  if((f.dwFileAttributes&0x110)!=0x110||(!own[i]&&!f.cFileName[i])||wlen(f.cFileName)>40)continue;      /* tylko dyski, bez karty radia */
  d[0]=0;wcat(d,L"\\");wcat(d,f.cFileName);wcat(d,L"\\AndroidAuto");if(GetFileAttributesW(d)==0xffffffffUL)continue;
  here=TRUE;if(done)continue;wcat(d,L"\\Raporty");CreateDirectoryW(d,0);k=wlen(d);
  bflush();if(rep!=INVALID_HANDLE_VALUE){CloseHandle(rep);rep=INVALID_HANDLE_VALUE;}      /* otwartego do zapisu nie da sie skopiowac */
  for(i=0;i<4;i++){car_name(a,i);if(GetFileAttributesW(a)==0xffffffffUL)break;
   d[k]=0;wcat(d,a+wlen(DIR));if(same(a,d))continue;
   if(CopyFileW(a,d,FALSE)&&same(a,d))n++;else bad++;}
  /* Android Auto bez aplikacji nie ma jak odeslac raportow do telefonu, wiec tez ida na pendrive. */
  {static const WCHAR*const aa[]={L"\\Storage Card\\Hyundai148\\HyundaiAA-report.txt",L"\\Storage Card\\Hyundai148\\HyundaiAA-report-prev.txt",L"\\Storage Card\\HyundaiNav\\nav_log.txt"};DWORD z;
   for(i=0;i<3;i++){if(GetFileAttributesW(aa[i])==0xffffffffUL)continue;for(z=wlen(aa[i]);aa[i][z]!=L'\\';z--){}d[k]=0;wcat(d,aa[i]+z);if(car_copy_open(aa[i],d))n++;else bad++;}}
  car_name(a,0);rep=CreateFileW(a,GENERIC_WRITE,FILE_SHARE_READ,0,4,FILE_ATTRIBUTE_NORMAL,0);if(rep!=INVALID_HANDLE_VALUE)SetFilePointer(rep,0,0,2);
  at();s("raporty na pendrive: ");u(n);s(", bledow ");u(bad);nl();
 }while(FindNextFileW(x,&f));
 FindClose(x);done=here;
}
/* Zrodlo dzwieku radia: bajt 0 pamieci StatusBarSharedMemory programu Lisa (5 = muzyka Bluetooth). Tylko odczyt; 99 = nie wiadomo. */
static DWORD car_source(void){static const volatile BYTE*m;if(!m){HANDLE x=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,0,L"StatusBarSharedMemory");if(x){m=(const volatile BYTE*)MapViewOfFile(x,4,0,0,0);if(!m)CloseHandle(x);}}return m?m[0]:99;}
/* Odtwarzacz zabity albo zawieszony mogl zostawic wlaczona nakladke z ostatnia klatka nad ekranem radia: gasimy ja za niego. */
int ExtEscape(HDC,int,int,const void*,int,void*);
static void car_plane_off(void){DWORD one=1,del[8]={1};HDC dc=GetDC(0);if(!dc)return;at();s("nakladka zgaszona przez usluge: ");u((DWORD)ExtEscape(dc,0x00229c48,4,&one,0,0));ExtEscape(dc,0x00229c50,32,del,0,0);ReleaseDC(0,dc);nl();}
/* Lzejszy obraz (640x384) tylko na zyczenie z menu i tylko, gdy uklad graficzny umie go powiekszyc. small_bad: telefon go nie przyjal. */
static DWORD car_width=800,small_bad,small_sw;
static DWORD car_want(void){return cc->picture==1&&!small_bad&&!small_sw?640:800;}
static void car_player_quit(void){if(pl_kind==2){live->diag_state=2;pl_kind=3;pl_t=GetTickCount();}}
static BOOL pl_kill;
/* pl_kind 3 = odtwarzacz sie konczy; siec na niego nie czeka. TRUE = zakonczony teraz. */
static BOOL car_player_done(void){
 if(!pl_kind)return FALSE;
 if(WaitForSingleObject(pl.process,0)){if(pl_kind==3&&GetTickCount()-pl_t>4000){at();s("odtwarzacz nie konczy sie, zatrzymany ");u(TerminateProcess(pl.process,22));nl();pl_t=GetTickCount();pl_kill=TRUE;}return FALSE;}
 if(pl_kill||!live->closed_by)car_plane_off();
 pl_kill=FALSE;
 CloseHandle(pl.process);at();s("odtwarzacz zamkniety, powod ");u(live->closed_by);s(", klatek ");u(live->au_fed);s(", pokazanych ");u(live->reserved[0]);nl();
 merge(VIDEO_LOG);pl_kind=0;cc->player=0;return TRUE;
}
/* Zwraca powod konca. */
static const char*car_session(void){
 DWORD t,k,last=0,ping=0,tries=0,sent=0,rec=0,rep_t,flush_t,key_t=0,fails=0,stop_t=0,ui=0,frames0=0,plays=au[0].starts,hinted=99,rx=0,rx_t=GetTickCount(),rx_ask=0,seen_t=0,perf=0,small_t=0,small_n=cc->picture,small_w=0,silent=0,quiet_t=0,quiet_w=500,mus_n=cc->music_n,voice_n=cc->voice;static const DWORD perf_at[4]={40000,50000,240000,250000};BOOL net=FALSE,saved=FALSE,had=FALSE,held=FALSE,vis=FALSE;const char*why=0;
 for(k=0;k<S_COUNT;k++)best[k]=0;
 nsvc=mdns=nseen=0;nin=CH_NCM_IN;nou=nin+1;if(!state()||(st.ncm_open[0]!=1&&!ncm_open(0)))return "brak sieci w telefonie";
 if(state()&&st.ncm_open[1]!=1)ncm_open(1);
 state();at();s("adres radia od telefonu: ");u(st.mac_ok);nl();if(st.mac_ok&&T_AirMac(st.mac,6))st.mac_ok=0;
 k=0;t=mfi(0,0,&k);if(t||T_AirCert(io+sizeof(CPL_IO),k))return "brak certyfikatu ukladu";
 car_width=car_want();T_AirMode(3,car_width);cc->width=car_width;T_AirMode(1,15);T_AirMode(0,0);T_AirReset(1);fn=0;capn=0;cap_miss=1;stage=1;need_idr=TRUE;SetThreadPriority(THREAD,2);
 for(t=GetTickCount();!net&&GetTickCount()-t<3000&&alive();){if(GetTickCount()-ping>=500){ping=GetTickCount();T_AirPing();}if(!net_turn())nap(5);net=as[S_PONG]!=0;}
 lazy=TRUE;rep_t=flush_t=GetTickCount();
 for(;;){
  t=GetTickCount();cc->beat=t;
  if(cc->cmd_end!=end_seen){why="koniec z menu";break;}
  if(!as[S_CTRL]){
   ses_live=0;
   if(had){had=FALSE;at();s("sesja przerwana na kroku: parowanie ");u(as[S_VERIFIED]);s(" podpis ");u(as[S_AUTH]);s(" SETUP ");u(as[S_SETUP]);s(" obraz ");u(as[S_FRAMES]);nl();
    if(as[S_FRAMES])tries=0;else if(car_width==640&&as[S_INFO]&&++small_t>=2){small_bad=1;text("telefon nie przyjal obrazu 640x384, wracam do 800x480");}
    if(car_width!=car_want()){car_width=car_want();tries=small_t=0;}
    T_AirMode(3,car_width);cc->width=car_width;
    car_state(CAR_RETRY,0);car_player_quit();held=FALSE;T_AirMode(0,0);T_AirReset(1);fn=0;frames0=0;need_idr=TRUE;sent=t-6000;T_AirStat((BYTE*)as,sizeof(as));}
   if(!iap_live){
    if(rec++>=8){why="iAP2 przerwane";break;}
    if(!state()||st.phase!=PH_READY){why="telefon odlaczony";break;}
    if(!again())continue;
    t=GetTickCount();sent=0;}
   if(!net&&t-ping>=1000){ping=t;T_AirPing();net=as[S_PONG]!=0;}
   if(!sent||t-sent>=8000||(avail_new&&t-sent>=300)){if(tries>=15){why="telefon nie otwiera sesji";break;}
    tries++;sent=t;k=start_session();at();s("CarPlayStartSession nr ");u(tries);s(", wyslane ");u(k);nl();car_state(CAR_CONNECTING,tries>2?2:0);}
  }else had=TRUE;
  if(small_n!=cc->picture){small_n=cc->picture;small_bad=0;}
  if(live&&pl_kind==2&&live->geometry==2)hw_good=TRUE;
  if(live&&pl_kind==2&&!pl_plain&&live->geometry==3)hw_good=FALSE;
  if(live&&pl_kind==2&&!pl_plain&&live->geometry==3&&!small_sw){small_sw=1;text("bez ukladu graficznego: obraz zostaje 800x480");}
  if(as[S_CTRL]&&car_width==640&&!as[S_FRAMES]){if(!small_w)small_w=t|1;else if((LONG)(t-small_w)>12000){      /* ze znakiem: t|1 bywa o 1 wieksze od t, a wtedy 640 przepadalo po 1 ms (auto 2026-12-27) */
   small_w=0;small_bad=1;text("brak obrazu 640x384, wracam do 800x480");}}else small_w=0;
  if(as[S_CTRL]&&car_width!=car_want()){at();s("nowa sesja, obraz ");u(car_want());nl();T_AirMode(2,0);for(k=0;k<20;k++)if(!net_turn())Sleep(2);}
  if(!net_turn())rest();
  if(best[S_PAIRED]&&!saved){saved=TRUE;air_save();}
  /* obraz: tylko gdy starter chce go na ekranie */
  if((cc->want_visible!=0)!=vis){vis=!vis;if(vis){need_idr=TRUE;need_t=t;key_t=t-1001;stop_t=0;fails=0;}else{car_player_quit();if(held){held=FALSE;T_AirMode(0,0);}}}
  if(car_player_done()){k=live->closed_by;need_idr=TRUE;need_t=t;held=FALSE;T_AirMode(0,0);stop_t=t;if(vis&&k!=5&&k!=6&&k!=2&&++fails>=3){text("odtwarzacz zamyka sie sam");cc->menu_service++;}}
  {static BYTE a[720000];int r;DWORD n;while((r=T_AirVideo(a,sizeof(a)))>4){n=(DWORD)r-4;
   if(!vis||pl_kind==3||fails>=3||(stop_t&&t-stop_t<1000))continue;
   if(need_idr&&!a[0])continue;
   if(!pl_kind){if(!player_start(2)){fails++;stop_t=t;continue;}cc->player=1;}
   if(a[0])idr_t=GetTickCount();
   need_idr=!live_put(live,a+4,n,a[0]|(GetTickCount()<<1));if(need_idr){need_t=GetTickCount();live->au_dropped++;}
   behind=lag();if(behind>behind_max)behind_max=behind;}}
  if(as[S_FRAMES]!=frames0){frames0=as[S_FRAMES];if(!ses_live)ses_live=t|1;car_state(CAR_LIVE,0);}
  if(live&&pl_kind==2){live->diag_beat=GetTickCount();touch_turn(t);}
  behind=lag();if(as[S_FRAMES]!=dl_f){dl_f=as[S_FRAMES];dl_n++;dl_sum+=as[S_DELAY];if(as[S_DELAY]>dl_max)dl_max=as[S_DELAY];}
  if(pl_kind==2){if(!held&&behind>=2){held=TRUE;T_AirMode(0,1);}else if(held&&behind<=1){held=FALSE;T_AirMode(0,0);}}
  if(vis&&(as[S_NEEDKEY]||need_idr||(pl_kind==2&&behind>=25&&t-idr_t>=2500))&&as[S_FRAMES]&&t-key_t>1000){key_t=t;key_n++;T_AirKeyFrame();}
  if((cc->audio_mode!=0)!=au_mode){au_mode=!au_mode;au_close(0);au_close(1);au_voice(0);}
  if(as[S_AUDIO]){au_turn();mic_turn();}else if(mic_h)mic_turn();
  if(au[0].starts!=plays){plays=au[0].starts;k=car_source();                 /* muzyka ruszyla, a radio gra z innego zrodla: podpowiedz na ekranie, raz na zrodlo */
   if(!au_mode&&!cc->muted&&au[0].h&&!au[0].dev&&k<=6&&k!=5&&k!=hinted){hinted=k;cc->hint++;at();s("zrodlo radia ");u(k);s(", podpowiedz");nl();}}
  /* Starter wybral inne zrodlo: telefon ma zatrzymac muzyke, a nie grac dalej po cichu. Powrot: oddajemy mu dzwiek. */
  if(cc->music_n!=mus_n){mus_n=cc->music_n;silent=0;quiet_t=t;quiet_w=2000;}      /* telefon sam wzial dzwiek (uzytkownik wcisnal graj): starter ma 2 s na przelaczenie sie na CarPlay */
  if(as[S_CTRL]&&as[S_EVENT]&&t-quiet_t>=quiet_w&&(cc->muted!=0)!=silent&&(silent||!cc->muted||(cc->music_t&&t-cc->music_t<3000))){quiet_t=t;quiet_w=500;if(!T_AirMode(4,!silent)){silent=!silent;at();s(silent?"inne zrodlo w radiu: telefon ma zatrzymac muzyke":"radio oddaje dzwiek telefonowi");nl();}}
  if(!as[S_CTRL])silent=0;
  if(cc->voice!=voice_n){voice_n=cc->voice;k=as[S_CTRL]&&as[S_EVENT]&&!T_AirMode(5,0);at();s(k?"przycisk glosu na kierownicy: prosba o Siri":"przycisk glosu na kierownicy: telefon nie jest gotowy");nl();}
  if(as[S_UI]!=ui){if(as[S_UI]>ui)cc->menu_service++;ui=as[S_UI];}      /* ikona wyjscia w CarPlay: menu startera */
  /* Cisza od telefonu: po 15 s prosba o klatke (zywy odpowie obrazem albo RST), po 30 s nowa sesja. */
  if(!as[S_CTRL]||as[S_RXTCP]!=rx){rx=as[S_RXTCP];rx_t=t;rx_ask=0;}
  else if(t-rx_t>=30000){rx_t=t;rx_ask=0;text("telefon milczy 30 s, nowa sesja");T_AirMode(2,0);for(k=0;k<20;k++)if(!net_turn())Sleep(2);}
  else if(t-rx_t>=15000&&!rx_ask){rx_ask=1;T_AirKeyFrame();}
  if(t-last>=250){last=t;if(!alive()){why="telefon odlaczony";break;}}
  if(as[S_FRAMES]&&!seen_t)seen_t=t;
  if(seen_t&&perf<4&&t-seen_t>=perf_at[perf]){cpu_use(perf&1);perf++;}      /* kto zajmuje procesor przy obrazie i dzwieku: dwa odcinki po 10 s */
  if(t-rep_t>=20000){rep_t=t;progress();}
  if(t-flush_t>=(au[0].h&&au_busy(0)?60000UL:10000UL)){      /* zapis na karte rzadziej, gdy gra muzyka */
flush_t=t;bflush();FlushFileBuffers(rep);}
 }
 SetThreadPriority(THREAD,3);lazy=FALSE;bflush();progress();mic_close();au_close(0);au_close(1);au_voice(0);
 car_player_quit();for(t=GetTickCount();pl_kind&&GetTickCount()-t<6000;){car_player_done();Sleep(30);}
 at();s("koniec sesji: ");s(why);nl();
 if(cc->cmd_end!=end_seen){T_AirMode(2,0);for(k=0;k<20;k++)if(!net_turn())Sleep(2);}
 return why;
}
static void car_dead(DWORD why){at();s("usluga zatrzymana, kod ");u(why);kv("status",st.status);kv("hash",st.hash_bad);kv("err",st.last_error);nl();bflush();for(;;){car_state(CAR_ERROR,why);car_copy();Sleep(3000);}}      /* sterownik zostaje, wiec proces sie nie konczy */
static void car_main(void){
 HANDLE m=CreateFileMappingW(INVALID_HANDLE_VALUE,0,LIVE_PAGE_READWRITE,0,sizeof(NAVCTL),CP_CTL_NAME);NAVCTL*c=m?(NAVCTL*)MapViewOfFile(m,LIVE_FILE_MAP_WRITE,0,0,0):0;DWORD i,n,t,bad,lost=0;
 if(c)cc=c;
 if(cc->magic!=NAVCTL_MAGIC){cc->want_visible=1;cc->magic=NAVCTL_MAGIC;}
 t0=GetTickCount();end_seen=cc->cmd_end;start_seen=cc->cmd_start;car_log();car_state(CAR_LOADING,0);
 dev=CreateFileW(L"CPL1:",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);
 if(dev==INVALID_HANDLE_VALUE){RegisterDevice(L"CPL",1,DLL,0);dev=CreateFileW(L"CPL1:",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);}
 if(dev==INVALID_HANDLE_VALUE)car_dead(2);
 for(i=0;;i++){                                                 /* 105: w USB jest urzadzenie, ktorego nikt nie wzial (np. telefon podlaczony wczesniej) */
  if(!ctl(CPL_ARM,DLL,sizeof(DLL),&st,sizeof(st),&n)||(st.status!=10&&st.status!=105&&(st.status!=111||i>=40)))car_dead(4);
  if(st.status==10)break;
  if(i==4)car_state(CAR_REPLUG,0);
  Sleep(500);}
 text("sterownik uzbrojony");wake=CreateEventW(0,FALSE,FALSE,CPL_WAKE);
 n=mfi(0,0,&t);at();s("uklad MFi: wynik ");u(n);nl();if(n)car_dead(3);
 car_state(CAR_LOADING,1);SetThreadPriority(THREAD,5);n=tls_load();SetThreadPriority(THREAD,3);if(!n)car_dead(5);
 for(bad=0;;){
  car_state(CAR_WAIT_PHONE,0);for(i=0;;i++){if(!state()){if(!lost)lost=GetTickCount()|1;else if((LONG)(GetTickCount()-lost)>20000)car_dead(6);Sleep(200);continue;}
   lost=0;if(st.phase==PH_READY)break;      /* sterownik zajety przelaczaniem telefonu */
   if(st.phase==PH_FAILED)car_state(CAR_REPLUG,0);else if(cc->state!=CAR_WAIT_PHONE)car_state(CAR_WAIT_PHONE,0);
   end_seen=cc->cmd_end;if(i%20==19)car_copy();
   Sleep(100);}
  car_log();car_state(CAR_PREPARE,0);
  for(bad=0;;){const char*w="brak rozmowy z telefonem";
   if(test_mux()&&(w="telefon nie przyjal radia",carplay())){w=car_session();if(best[S_FRAMES])bad=0;}
   hang_up();FlushFileBuffers(rep);if(!state()||st.phase!=PH_READY)break;
   if(cc->cmd_end!=end_seen){end_seen=cc->cmd_end;start_seen=cc->cmd_start;car_state(CAR_ENDED,0);while(cc->cmd_start==start_seen&&state()&&st.phase==PH_READY)Sleep(200);bad=0;}
   else if(auth==4||++bad>=4||denied){text(w);car_state(CAR_REPLUG,denied?1:0);while(state()&&st.phase==PH_READY&&cc->cmd_start==start_seen)Sleep(200);start_seen=cc->cmd_start;bad=0;denied=FALSE;}
   else{car_state(CAR_RETRY,1);nap(2000);}
   if(!state()||st.phase!=PH_READY)break;
   car_state(CAR_PREPARE,0);}
  dump();bflush();FlushFileBuffers(rep);
 }
}
