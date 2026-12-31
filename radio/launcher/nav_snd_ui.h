/* The sound screen itself: what plays, then how loud. What the choices do is in nav_snd.h. */
static void open_page(int p);static const RECT p_back={20,10,190,58};                         /* "Back" of every screen below the home screen */
#define S_Y(k) (192+56*(LONG)(k))
#define S_L 346
#define S_W 344
static RECT s_rect(LONG l,LONG t,LONG r,LONG b){RECT q;q.left=l;q.top=t;q.right=r;q.bottom=b;return q;}
static BOOL snd_there(DWORD o){return o==SRC_CP?GetFileAttributesW(CP_MARK)!=0xffffffffUL:o==SRC_MUZ?mus_there:TRUE;}
static RECT s_src(DWORD o){
 DWORD i,n=0,k=0;LONG w;for(i=SRC_RADIO;i<SRC_N;i++)if(snd_there(i)){if(i<o)k++;n++;}
 w=(LONG)(768/n);return s_rect(20+w*(LONG)k,68,20+w*(LONG)k+w-8,158);
}
/* The rows: 0 = the radio's own volume, then snd_vol[i-1]. What is not installed has none. */
static DWORD s_rows(BYTE*o){DWORD i,n=0;for(i=0;i<5;i++)if(!((i==2&&!snd_there(SRC_CP))||(i==3&&!mus_there)))o[n++]=(BYTE)i;return n;}
static DWORD snd_now(void){return snd_owner?snd_owner:snd_src==5?SRC_BT:snd_src<=6?SRC_RADIO:SRC_AUTO;}
NOINLINE static void page_head(HDC dc,const WCHAR*title){
 ui_text(dc,64,10,186,58,TR(L"Wroc",L"Back"),1,FALSE,0x25);ui_text(dc,200,10,600,58,title,0,FALSE,0x25);
}
NOINLINE static void page_tiles(DWORD me){ui_tile(&p_back,me,0,2);ui_icon(p_back.left+14,18,ico_back,1,me,0);}
static const BYTE*const s_ico[SRC_N]={0,ico_radio,ico_bt,ico_phone,ico_phone,ico_note,ico_mixer};
static const WCHAR*const s_name[2][SRC_N]={{L"",L"Radio",L"Bluetooth",L"Android",L"CarPlay",L"Muzyka",L"Miks"},{L"",L"Radio",L"Bluetooth",L"Android",L"CarPlay",L"Music",L"Mix"}};
/* "Miks: Bluetooth, Android. ..." */
static const WCHAR*mix_text(void){
 static WCHAR s[160];DWORD i,n=0;s[0]=0;wcat(s,TR(L"Miks: ",L"Mix: "));for(i=SRC_BT;i<SRC_MIX;i++)if(snd_there(i)&&mix_has(i)){if(n++)wcat(s,L", ");wcat(s,s_name[en][i]);}
 wcat(s,TR(L". Dotknij zrodlo, aby je dodac albo wylaczyc.",L". Touch a source to add it or take it out."));return s;
}
/* A bright tile: what plays. In the mix all that take part, and the mix itself. */
static BOOL s_lit(DWORD i){return snd_owner==SRC_MIX?i==SRC_MIX||(i!=SRC_RADIO&&mix_has(i)):i==snd_now();}
NOINLINE static void snd_paint(HDC dc,DWORD me){
 static const WCHAR*const what[2][SRC_N]={{L"Zrodlo wybrane w radiu.",L"Gra radio. Telefony i muzyka z karty sa wyciszone.",L"Gra muzyka z telefonu przez Bluetooth.",L"Gra Android Auto.",L"Gra CarPlay.",L"Gra muzyka z karty radia.",0},
  {L"The source chosen on the radio.",L"The radio plays. Phones and music from the card are silent.",L"Music from the phone over Bluetooth plays.",L"Android Auto plays.",L"CarPlay plays.",L"Music from the radio card plays.",0}};
 static const WCHAR*const row[2][5]={{L"Glosnosc radia",L"Android Auto",L"CarPlay",L"Muzyka",L"Mowa i rozmowy"},{L"Radio volume",L"Android Auto",L"CarPlay",L"Music",L"Guidance and calls"}};
 DWORD i,k,n;RECT r;WCHAR v[12];BYTE rows[5];
 page_tiles(me);n=s_rows(rows);
 for(i=SRC_RADIO;i<SRC_N;i++)if(snd_there(i)){r=s_src(i);ui_tile(&r,me,s_lit(i),2);ui_icon((r.left+r.right)/2-16,r.top+12,s_ico[i],1,me,s_lit(i));}
 for(k=0;k<n;k++){LONG y=S_Y(k),x;i=rows[k];
  r=s_rect(256,y,336,y+48);ui_tile(&r,me,0,2);r=s_rect(700,y,780,y+48);ui_tile(&r,me,0,2);
  if(!i)continue;
  r=s_rect(S_L,y+7,S_L+S_W,y+41);ui_tile(&r,me,0,2);if(snd_vol[i-1]){r.right=S_L+(LONG)snd_vol[i-1]*S_W/VOL_MAX;ui_tile(&r,me,1,2);}
  x=S_L+100*S_W/VOL_MAX;for(r.top=y+2;r.top<y+46;r.top++)if(r.top<y+7||r.top>=y+41)ui_cv[(UH-1-r.top)*UW+x]=ui_cv[(UH-1-r.top)*UW+x+1]=(BYTE)(BG+SLOT*me+16);      /* marks 100 % */
 }
 ui_show(dc);page_head(dc,TR(L"Dzwiek",L"Sound"));
 for(i=SRC_RADIO;i<SRC_N;i++)if(snd_there(i)){r=s_src(i);ui_text(dc,r.left,r.top+50,r.right,r.top+80,s_name[en][i],1,s_lit(i),0x25);}
 ui_text(dc,20,160,780,190,hint_on==3?status_text():snd_want!=99?TR(L"Przelaczam radio...",L"Switching the radio..."):mbt_text()?mbt_text():snd_owner==SRC_MIX?mix_text():snd_silent?TR(L"iPhone nadaje cisze: sprawdz w nim, co gra i czy ma internet.",L"The iPhone sends silence: check what it plays and if it is online."):what[en][snd_owner],2,FALSE,0x25);
 for(k=0;k<n;k++){LONG y=S_Y(k);i=rows[k];
  ui_text(dc,24,y,252,y+48,row[en][i],1,FALSE,0x24);ui_text(dc,256,y,336,y+48,L"-",0,FALSE,0x25);ui_text(dc,700,y,780,y+48,L"+",0,FALSE,0x25);
  if(!i){ui_text(dc,S_L,y,S_L+S_W,y+48,TR(L"tak samo jak galka",L"the same as the knob"),2,FALSE,0x25);continue;}
  v[0]=0;wdec(v,snd_vol[i-1]);wcat(v,L" %");ui_text(dc,S_L,y+7,S_L+S_W,y+41,v,2,FALSE,0x25);
 }
}
static BOOL snd_click(LONG x,LONG y){
 DWORD i,k,n;RECT r;BYTE rows[5];
 for(i=SRC_RADIO;i<SRC_N;i++)if(snd_there(i)){r=s_src(i);if(inr(&r,x,y)){snd_tile(i);InvalidateRect(navw,0,TRUE);return TRUE;}}
 n=s_rows(rows);
 if(GetTickCount()-page_t<400)return TRUE;                        /* the second tap of a double tap on "Sound": the sliders have just appeared under that tile, it set a volume of 0 to 80 % */
 for(k=0;k<n;k++)if(y>=S_Y(k)-3&&y<S_Y(k)+53){
  int d=x>=250&&x<341?-1:x>=695?1:0;LONG v;i=rows[k];
  if(!i){HWND l=lisa();if(d&&l)PostMessageW(l,0x8064,(8UL<<16)|(d>0?0x3046UL:0x3047UL),0);return TRUE;}               /* as the voice control: three steps of the knob */
  v=snd_vol[i-1];if(d)v+=10*d;else if(x>=341&&x<695)v=((x-S_L)*VOL_MAX/S_W+5)/10*10;else return TRUE;
  snd_vol[i-1]=(BYTE)(v<0?0:v>VOL_MAX?VOL_MAX:v);snd_dirty=GetTickCount()|1;snd_apply();return TRUE;}
 return FALSE;
}
