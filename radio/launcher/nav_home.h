/* The home screen (what is used while driving: the phone, music, sound, the radio) and the settings (what is set once). Included into HyundaiNav.c.
 *
 * Home is one screen for two cases: waiting for a phone (menu = FALSE: its picture comes up by itself) and the menu over a connected phone (menu = TRUE:
 * the picture is put away until the card is touched). What plays now has a bright edge and says so. Every other screen has "Back" in the same corner. */
static const RECT h_set={590,10,780,58},h_card={20,68,780,258},h_end={620,113,764,213};
/* A phone is being connected or connected. */
static BOOL phone_on(void){return (ctl->state>=CAR_PREPARE&&ctl->state<=CAR_LIVE)||ctl->state==CAR_RETRY||(cp->state>=CAR_PREPARE&&cp->state<=CAR_LIVE)||cp->state==CAR_RETRY;}
/* One of our screens; home without a phone waits for one. */
NOINLINE static void open_page(int p){page=p;page_t=GetTickCount();music=FALSE;menu=p!=P_HOME||phone_on();apply();}
enum {H_MUS,H_SND,H_RAD};
static RECT h_tile(DWORD i){LONG n=mus_there?3:2,k=(LONG)i-(mus_there?0:1);return s_rect(20+770*k/n,268,10+770*(k+1)/n,470);}

/* Everything the card says about the phone is status_text(). */
NOINLINE static void home_paint(HDC dc,DWORD me){
 static const BYTE*const ico[3]={ico_note,ico_speaker,ico_radio};static const WCHAR*const rad[7]={L"Radio FM",L"Radio AM",L"CD",L"USB",L"iPod",L"Bluetooth",L"AUX"};
 static const WCHAR*const name[2][3]={{L"Muzyka",L"Dzwiek",L"Radio"},{L"Music",L"Sound",L"Radio"}};static const WCHAR*const sub[2][3]={{L"z karty radia",L"zrodlo i glosnosc",L"wroc do radia"},{L"from the radio card",L"source and volume",L"back to the radio"}};
 DWORD i,now=snd_now();BOOL on=phone_on(),ph=now==SRC_AA||now==SRC_CP,hl[3];RECT r;WCHAR s[60];SYSTEMTIME t;const WCHAR*x;LONG h;
 hl[H_MUS]=now==SRC_MUZ;hl[H_SND]=now==SRC_MIX;hl[H_RAD]=now==SRC_RADIO||now==SRC_BT;
 ui_tile(&h_set,me,0,2);ui_icon(604,18,ico_gear,1,me,0);
 ui_tile(&h_card,me,ph?2:0,ph?4:2);ui_icon(48,131,ico_phone,0,me,0);if(on)ui_tile(&h_end,me,0,2);
 for(i=mus_there?0:1;i<3;i++){r=h_tile(i);ui_tile(&r,me,hl[i]?2:0,hl[i]?4:2);ui_icon((r.left+r.right)/2-32,r.top+26,ico[i],0,me,0);}
 ui_show(dc);
 GetLocalTime(&t);s[0]=0;wdec(s,t.wHour);wcat(s,L":");wdec2(s,t.wMinute);ui_text(dc,24,10,130,58,s,0,FALSE,0x24);
 x=now==SRC_RADIO||now==SRC_BT?rad[snd_src<=6?snd_src:now==SRC_BT?5:0]:now==SRC_AA?L"Android Auto":now==SRC_CP?L"CarPlay":now==SRC_MUZ?name[en][0]:now==SRC_MIX?s_name[en][now]:0;
 if(x){s[0]=0;wcat(s,TR(L"Gra: ",L"Playing: "));wcat(s,x);ui_text(dc,140,10,580,58,s,1,FALSE,0x24);}
 ui_text(dc,640,10,776,58,TR(L"Ustawienia",L"Settings"),1,FALSE,0x25);
 h=on?604:764;x=status_text();ui_text(dc,136,94,h,138,cp_on()?L"CarPlay":!on&&cp_tried&&cp->state?L"Android Auto / CarPlay":L"Android Auto",0,FALSE,0x24);
 ui_text(dc,136,146,h,254,x,1,FALSE,0x10);
 if(on)ui_label(dc,&h_end,TR(L"Zakoncz",L"End"),0,FALSE);
 for(i=mus_there?0:1;i<3;i++){r=h_tile(i);ui_text(dc,r.left,r.top+104,r.right,r.top+144,name[en][i],0,FALSE,0x25);ui_text(dc,r.left,r.top+148,r.right,r.top+174,hl[i]?TR(L"teraz gra",L"playing now"):sub[en][i],2,hl[i]?2:0,0x25);}
}
static void home_click(LONG x,LONG y){
 RECT m=h_tile(H_MUS),s=h_tile(H_SND),r=h_tile(H_RAD);
 if(inr(&h_set,x,y))open_page(P_SET);
 else if(phone_on()&&inr(&h_end,x,y)){if(cp_on()){note(L"End CarPlay (menu)");cp->cmd_end++;}else{note(L"End AA (menu)");ctl->cmd_end++;}}
 else if(inr(&h_card,x,y))nav_show();
 else if(mus_there&&inr(&m,x,y))music_show();
 else if(inr(&s,x,y)){snd_back=FALSE;open_page(P_SND);}
 else if(inr(&r,x,y)){note(L"Hide (menu)");nav_on=FALSE;apply();lisa_screen();}
}

/* ---- settings: cards in two columns, each is one button; what is not installed is not there ---- */
enum {I_CLK,I_MUS,I_JAS,I_SND,I_TLO,I_LANG,I_ADV,I_FPS,I_PIC,I_CE,I_N};      /* from I_FPS on: under "Advanced" */
#ifdef NAV_TLO
static void tlo_open(void);static const WCHAR*const t_name[2][6];
#define NO_TLO FALSE
#else
#define NO_TLO TRUE
#endif
static DWORD set_list(BYTE*o){BOOL adv=page==P_ADV;DWORD i,n=0;for(i=adv?I_FPS:0;i<(adv?I_N:I_FPS);i++)if(!((i==I_MUS&&!mus_have)||(i==I_PIC&&!snd_there(SRC_CP))||(i==I_TLO&&NO_TLO)))o[n++]=(BYTE)i;return n;}
static RECT set_rect(DWORD k){LONG l=k&1?405:20,t=68+81*(LONG)(k>>1);return s_rect(l,t,l+375,t+75);}
/* The state of a switch, or -1: the value is a text. */
static int set_on(DWORD i){return i==I_CLK?ctl->clock_mode!=0:i==I_MUS?mus_there:-1;}
NOINLINE static void set_paint(HDC dc,DWORD me){
 static const WCHAR*const name[2][I_N]={{L"Czas z telefonu",L"Odtwarzacz Muzyka",L"Jasnosc ekranu",L"Dzwiek z telefonu",L"Wyglad ekranow",L"Jezyk / Language",L"Zaawansowane",L"Android Auto: obraz",L"CarPlay: obraz",L"Windows CE (Go Out)"},
  {L"Time from the phone",L"Music player",L"Backlight",L"Phone sound",L"Look of the screens",L"Jezyk / Language",L"Advanced",L"Android Auto: picture",L"CarPlay: picture",L"Windows CE (Go Out)"}};
 BYTE it[I_N];DWORD k,n=set_list(it);RECT r;
 page_tiles(me);for(k=0;k<n;k++){int v=set_on(it[k]);r=set_rect(k);ui_tile(&r,me,0,2);if(v>=0)ui_switch(r.right-76,r.top+9,me,v);}
 ui_show(dc);page_head(dc,page==P_ADV?name[en][I_ADV]:TR(L"Ustawienia",L"Settings"));ui_text(dc,620,10,776,58,NAV_VERSION,2,FALSE,0x26);
 for(k=0;k<n;k++){
  WCHAR j[12];const WCHAR*v=0,*d=0;DWORD i=it[k];r=set_rect(k);
  switch(i){
   case I_CLK:d=ctl->clock_mode?TR(L"telefon ustawia zegar radia",L"the phone sets the radio clock"):TR(L"zegar radia bez zmian",L"the radio clock is left alone");break;
   case I_MUS:d=mus_there?TR(L"kafel Muzyka na ekranie glownym",L"the Music tile on the home screen"):TR(L"ukryty, pliki zostaja w radiu",L"hidden, the files stay on the radio");break;
   case I_JAS:j[0]=0;if(!jas_v[jas_night])wcat(j,TR(L"fabryczna",L"factory"));else{wdec(j,jas_v[jas_night]);wcat(j,L" %");}v=j;d=TR(L"dzien, noc i kamera cofania",L"day, night and rear camera");break;
   case I_SND:v=ctl->audio_mode?L"mono":L"stereo";d=ctl->audio_mode?TR(L"kanal nawigacji, gra tez przy radiu",L"navigation channel, also over FM"):TR(L"przez zrodlo Bluetooth radia",L"over the radio's Bluetooth source");break;
   case I_FPS:v=ctl->video_30?TR(L"30 kl/s",L"30 fps"):TR(L"60 kl/s",L"60 fps");d=ctl->state==CAR_LIVE?TR(L"zmiana po podlaczeniu od nowa",L"changes when plugged in again"):TR(L"zwykle 30, jest plynniejsze",L"usually 30, it is smoother");break;
   case I_PIC:v=cp->picture?L"640":L"800";d=!cp->picture?TR(L"ostrzejszy, ale wolny",L"sharper, but slow"):cp->width==800&&cp->state==CAR_LIVE?TR(L"telefon nie przyjal 640, jest 800",L"the phone did not take 640"):TR(L"zwykle 640, jest plynniejszy",L"usually 640, it is smoother");break;
   case I_ADV:d=TR(L"obraz telefonow, Windows CE",L"picture of the phones, Windows CE");break;
#ifdef NAV_TLO
   case I_TLO:v=t_name[en][ui_slot(ui_look)];d=TR(L"tla i przyciski radia",L"backgrounds and buttons");break;
#endif
   case I_LANG:v=TR(L"polski",L"English");d=TR(L"dotknij: English",L"touch: polski");break;
   case I_CE:d=TR(L"serwis: zamyka radio do restartu",L"service: closes the radio");break;
  }
  ui_text(dc,r.left+16,r.top+8,r.right-16,r.top+40,name[en][i],1,FALSE,0x24);if(v)ui_text(dc,r.left+16,r.top+8,r.right-16,r.top+40,v,1,2,0x26);
  ui_text(dc,r.left+16,r.top+41,r.right-16,r.top+67,d,2,FALSE,0x24);
 }
}
static void set_click(LONG x,LONG y){
 BYTE it[I_N];DWORD k,n=set_list(it);RECT r;
 for(k=0;k<n;k++){r=set_rect(k);if(!inr(&r,x,y))continue;
  switch(it[k]){
   case I_CLK:clock_switch();break;
   case I_MUS:mus_switch();break;
   case I_JAS:jas_look();open_page(P_JAS);break;
   case I_SND:sound_switch();break;
   case I_FPS:fps_switch();break;
   case I_PIC:small_switch();break;
#ifdef NAV_TLO
   case I_TLO:tlo_open();break;
#endif
   case I_LANG:set_english(!en);note(en?L"Texts: English":L"Texts: Polish");InvalidateRect(navw,0,TRUE);break;
   case I_CE:go_out();break;
   case I_ADV:open_page(P_ADV);break;
  }
  return;}
}
