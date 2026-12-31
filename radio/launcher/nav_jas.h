/* Screen brightness, 1 to 100 %, for all screens (radio, phones, rear camera). Included into HyundaiNav.c (launcher).
 *
 * The message is the one the radio's settings program (Marge) sends to Lisa, 0x8064 with word 0x1153 (analysis\JASNOSC.md): bits 0-6 the brightness in %,
 * which Lisa passes to the MICOM, 7 = automatic day / night, 8-9 day / night by hand, then three levels of 7 bits. We put our value everywhere and keep
 * bits 7-9: only while bit 7 is set in Lisa's copy does Lisa tell us that the lights were switched on (0x0B) or off (0x2E). Until a test version they were cleared.
 * Lisa keeps the last word at 0x000E4CB8. A word with different levels was not sent by us, so it is the radio's own setting: remembered for "Factory".
 * Marge sends it after every start of the radio and from its screen Settings - Display; it does not answer our words, so nobody argues.
 * Three values, all remembered: day, night and rear camera (0 for the camera = as day or night). Which of the first two applies is told by Lisa. For the
 * i40 (car type 42) she goes only by the light sensor of the car, bit 0 of the MICOM's status (0x000E4C68, 1 = light enough), and never looks at the switch of the
 * lights, bit 6 (0x000E4C64): IsAutolightSupported, car 2026-12-29. Both are written to the log when they change. The camera is seen in Lisa's memory
 * (0x000E4BF0 = 1), because her message 0x35 comes only while the navigation is in front.
 * With the ignition switched off (0x0E) the radio goes on for some minutes, but half a minute later the sleeping car reports "day" at any hour (car 2026-12-29,
 * three times): until the navigation is used again a night stays a night.
 * A slider that does not apply now shows its brightness for 3 s after the last touch. In the car 70, 50, 30 and 15 % were tried (2026-12); 15 % is also the lowest
 * the radio uses itself. A lower one has to be confirmed on the screen within 10 s, or the last value comes back: a dark screen can not be repaired by touch. */
#define JAS_WORD 0x000E4CB8UL
#define JAS_CAM 0x000E4BF0UL
#define JAS_SWITCH 0x000E4C64UL
#define JAS_SENSOR 0x000E4C68UL
#define JAS_SURE 10000
#define JAS_SHOW 3000
static const WCHAR JAS_FILE[]=L"\\Storage Card\\HyundaiNav\\jasnosc.bin";
enum {J_DAY,J_NIGHT,J_CAM,J_N};
static BYTE jas_v[J_N],jas_low=15,jas_night,jas_cam,jas_k,jas_was,jas_drag,jas_dirty,jas_due,jas_off;static DWORD jas_fac,jas_try,jas_show,jas_save,jas_sent;      /* jas_v: 0 = factory, camera: as day or night; jas_k: the slider touched last */
static BOOL jas_ours(DWORD w){DWORD v=w&127;return (w>>10&127)==v&&(w>>17&127)==v&&(w>>24&127)==v;}
/* Lisa's word now; 0 = unreadable, or brightness 0 = the display was switched off, which is not ours to change. */
NOINLINE static DWORD jas_look(void){
 DWORD w=0;if(!lisa_read(JAS_WORD,&w)||!(w&127)||(w&127)>100)return 0;
 if(!jas_ours(w))jas_fac=w;
 return w;
}
/* Which one is on the screen now, and its value (0 = the radio's own). */
static DWORD jas_on(void){DWORD k=jas_cam?J_CAM:jas_show?jas_k:jas_night;return k==J_CAM&&!jas_v[k]?jas_night:k;}
/* What the slider stands at; 0 = not known. The radio's own value is known only for the one that applies. */
static DWORD jas_now(DWORD k){if(k==J_CAM&&!jas_v[k])k=jas_night;return jas_v[k]?jas_v[k]:k==jas_night?jas_fac&127:0;}
NOINLINE static void jas_send(void){
 HWND l=lisa();DWORD k=jas_on(),v=jas_v[k],w=v?(jas_fac&0x380)|v*0x01020401UL:jas_fac;BOOL ok=w&&l&&PostMessageW(l,0x8064,(4UL<<16)|0x1153UL,(LPARAM)w);WCHAR s[96];
 jas_sent=GetTickCount();if(jas_drag)return;                       /* no line in the log for every step of the finger */
 s[0]=0;wcat(s,k==J_CAM?L"Brightness (camera) ":k==J_NIGHT?L"Brightness (night) ":L"Brightness (day) ");wdec(s,w&127);wcat(s,v?L" %":L" %, factory");wcat(s,ok?L" posted to LISA":L" FAILED");note(s);
}
static const RECT j_ok={540,376,780,446};
NOINLINE static const RECT*j_r(DWORD k,DWORD part){                 /* one row of the page: - | slider | + | factory */
 static const short x[4][2]={{20,90},{100,520},{530,600},{620,780}};static RECT r;r.left=x[part][0];r.right=x[part][1];r.top=(LONG)(96+k*98);r.bottom=r.top+56;return &r;
}
static void jas_redraw(void){static const RECT r={20,64,780,480};if(page==P_JAS&&win_shown)InvalidateRect(navw,&r,FALSE);}
static void jas_back(void);
static void jas_touch(DWORD k){if(k==jas_k)return;jas_back();jas_k=(BYTE)k;if(jas_show)jas_dirty=1;}
static void jas_set(LONG v){
 if(!jas_try&&!jas_drag)jas_was=jas_v[jas_k];
 if(jas_k==jas_night)jas_show=0;else{if(!jas_show)jas_dirty=1;jas_show=GetTickCount()|1;}
 v=v<1?1:v>100?100:v;if(v==jas_v[jas_k])return;
 jas_v[jas_k]=(BYTE)v;jas_dirty=1;jas_save=GetTickCount()|1;jas_try=v<jas_low?jas_save:0;jas_redraw();
}
static void jas_step(LONG d){LONG v=(LONG)jas_now(jas_k);jas_set((v?v:50)+d);}
static void jas_factory(void){jas_v[jas_k]=0;jas_try=jas_show=0;jas_dirty=1;jas_save=GetTickCount()|1;jas_redraw();}
static void jas_back(void){if(jas_try){jas_v[jas_k]=jas_was;jas_try=0;jas_dirty=1;note(L"Brightness: the dark one was not confirmed, the last one is back");jas_redraw();}}
/* 0x0A, 0x0B, 0x2E from Lisa: a new word, or the lights. */
static void jas_msg(DWORD cmd){BYTE n=cmd==0x0B;if(jas_off&&!n)n=jas_night;if(n!=jas_night){jas_night=n;if(jas_drag||jas_try)jas_show=jas_k==n?0:GetTickCount()|1;jas_redraw();}jas_due=1;}
/* The navigation is used again: the ignition is on, the sensor counts. */
static void jas_awake(void){DWORD v;if(!jas_off)return;jas_off=0;if(jas_night&&lisa_read(JAS_SENSOR,&v)&&v==1){jas_night=0;jas_redraw();}jas_due=1;}
/* What Lisa has now against what was chosen. */
static void jas_check(DWORD now){
 static DWORD n,t;DWORD w=jas_look(),v=jas_v[jas_on()];if(!w||(v?jas_ours(w)&&(w&127)==v:!jas_ours(w)||!jas_fac))return;
 if(now-t>10000){t=now;n=0;}
 if(++n<=8)jas_send();                                              /* never an endless exchange, whoever else sends */
}
NOINLINE static void jas_look_round(DWORD now){                                /* the camera ten times a second, the lights of the car once */
 static DWORD t,was=~0U;DWORD v=0,q=0;WCHAR s[80];
 if((BYTE)(lisa_read(JAS_CAM,&v)&&v==1)!=jas_cam){jas_cam=!jas_cam;jas_due=1;}
 if(now-t<1000)return;
 t=now;if(!lisa_read(JAS_SENSOR,&v)||!lisa_read(JAS_SWITCH,&q)||v>1||q>1||(v|q<<1)==was)return;
 was=v|q<<1;s[0]=0;wcat(s,L"Lights of the car: sensor ");wcat(s,v?L"day":L"night");wcat(s,L", switch ");wcat(s,q?L"on":L"off");note(s);
}
static void jas_tick(void){
 static DWORD left;DWORD now=GetTickCount();BOOL here=page==P_JAS&&win_shown;
 jas_look_round(now);
 if(jas_dirty){jas_dirty=0;jas_send();}                             /* at most ten a second */
 else if(jas_due){jas_due=0;jas_check(now);}
 if(jas_try){DWORD s=(now-jas_try)/1000;if(!here||(LONG)(now-jas_try)>JAS_SURE)jas_back();else if(s!=left){left=s;jas_redraw();}}
 if(jas_show&&!jas_drag&&!jas_try&&(!here||(LONG)(now-jas_show)>JAS_SHOW)){jas_show=0;jas_dirty=1;}
 if(jas_save&&!jas_try&&(LONG)(now-jas_save)>2000){
  HANDLE h=CreateFileW(JAS_FILE,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);DWORD n,d[2];jas_save=0;d[0]=jas_v[J_DAY]|(DWORD)jas_v[J_NIGHT]<<8|(DWORD)jas_low<<16|(DWORD)jas_v[J_CAM]<<24;d[1]=jas_fac;
  if(h!=INVALID_HANDLE_VALUE){WriteFile(h,d,8,&n,0);CloseHandle(h);}}
}
static void jas_start(void){
 HANDLE h=CreateFileW(JAS_FILE,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);BYTE b[8];DWORD n=0,i;if(h==INVALID_HANDLE_VALUE)return;
 if(ReadFile(h,b,8,&n,0)&&n==8&&b[2]&&b[2]<=15){jas_low=b[2];for(i=0;i<J_N;i++){BYTE v=b[i==J_CAM?3:i];if(v<=100&&(!v||v>=jas_low))jas_v[i]=v;}jas_fac=b[4]|(DWORD)b[5]<<8|(DWORD)b[6]<<16|(DWORD)b[7]<<24;}
 CloseHandle(h);
}
static void jas_paint(HDC dc,DWORD me){
 DWORD k,v;WCHAR s[160];static const WCHAR*const name[2][J_N]={{L"Dzien",L"Noc",L"Kamera cofania"},{L"Day",L"Night",L"Rear camera"}};
 page_tiles(me);
 for(k=0;k<J_N;k++){RECT r;for(v=0;v<4;v++)ui_tile(j_r(k,v),me,v==3&&!jas_v[k],2);
  v=jas_now(k);if(v){r=*j_r(k,1);r.right=r.left+8+(LONG)v*(r.right-r.left-8)/100;ui_tile(&r,me,1,2);}}
 if(jas_try)ui_tile(&j_ok,me,1,2);
 ui_show(dc);page_head(dc,TR(L"Jasnosc ekranu",L"Backlight"));
 for(k=0;k<J_N;k++){const RECT*r=j_r(k,0);LONG t=r->top-30;
  ui_text(dc,20,t,300,t+28,name[en][k],1,FALSE,0x24);if(k==jas_night)ui_text(dc,620,t,780,t+28,TR(L"teraz",L"now"),1,2,0x25);
  s[0]=0;v=jas_now(k);if(jas_v[k]||(v&&k!=J_CAM)){wdec(s,v);wcat(s,L" %");}if(!jas_v[k])wcat(s,k==J_CAM?TR(L"jak dzien albo noc",L"as day or night"):v?TR(L", fabryczna",L", factory"):TR(L"fabryczna",L"factory"));
  ui_text(dc,300,t,520,t+28,s,1,FALSE,0x26);
  ui_text(dc,r->left,r->top,r->right,r->bottom,L"-",0,FALSE,0x25);r=j_r(k,2);ui_text(dc,r->left,r->top,r->right,r->bottom,L"+",0,FALSE,0x25);
  ui_label(dc,j_r(k,3),k==J_CAM?TR(L"Bez zmiany",L"No change"):TR(L"Fabryczna",L"Factory"),0,!jas_v[k]);}
 s[0]=0;
 if(jas_try){DWORD t=GetTickCount()-jas_try;ui_label(dc,&j_ok,TR(L"Zostaw",L"Keep it"),0,TRUE);
  wcat(s,TR(L"Bardzo ciemno. Dotknij Zostaw, inaczej\r\npoprzednia jasnosc wroci za ",L"Very dark. Touch Keep it, or the last\r\nbrightness is back in "));wdec(s,t<JAS_SURE?(JAS_SURE-t+999)/1000:0);wcat(s,L" s.");ui_text(dc,20,386,530,440,s,2,FALSE,0x10);}
 else ui_text(dc,20,364,780,474,TR(L"Dzien i noc przelacza czujnik swiatla w aucie, a nie przelacznik swiatel.\r\nKazdy suwak dziala od razu: jego jasnosc widac przez 3 sekundy.\r\nFabryczna: jasnosc ustawia radio.",L"The light sensor of the car changes between day and night, not the light switch.\r\nEvery slider works at once: its brightness is shown for 3 seconds.\r\nFactory: the radio sets the brightness."),2,FALSE,0x11);
}
static void jas_finger(LONG x){const RECT*r=j_r(jas_k,1);jas_set((x-r->left-8)*100/(r->right-r->left-8));}
static BOOL jas_down(LONG x,LONG y){
 DWORD k;for(k=0;k<J_N;k++){const RECT*r=j_r(k,1);if(x>=r->left-9&&x<r->right+9&&y>=r->top-8&&y<r->bottom+8){jas_touch(k);if(!jas_try)jas_was=jas_v[k];jas_drag=1;jas_finger(x);return TRUE;}}
 return FALSE;
}
static void jas_up(LONG x,LONG y){
 DWORD k;if(jas_drag){jas_drag=0;jas_dirty=1;return;}                /* the last step once more, with a line in the log */
 if(jas_try&&inr(&j_ok,x,y)){jas_low=jas_v[jas_k];jas_try=0;note(L"Brightness: the dark one was confirmed");jas_redraw();return;}
 for(k=0;k<J_N;k++)if(inr(j_r(k,0),x,y)){jas_touch(k);jas_step(-1);}else if(inr(j_r(k,2),x,y)){jas_touch(k);jas_step(1);}else if(inr(j_r(k,3),x,y)){jas_touch(k);jas_factory();}
}
