/* ---- obraz przez uklad graficzny radia: kolory i skalowanie robi ITE (Au1300), a nakladka 1 pokazuje wynik nad ekranem ----
 * Ta sama droga i te same wartosci co w fabrycznym rendererze, ktory pokazuje Android Auto (VideoRenderer.dll, format I420; NOTATKI.md):
 *   MEM1: pamiec z adresem fizycznym (IOCTL 0x220404 / 0x220408), ITE1: jedno zadanie = tabela 0x3A0 B (IOCTL 0x232008), sterownik ekranu: ExtEscape 0x229Cxx.
 * Rejestrow nie ruszamy sami, robia to fabryczne sterowniki. Gdy cokolwiek sie nie zgadza, zostaje rysowanie przez GDI. */
BOOL DeviceIoControl(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);int ExtEscape(HDC,int,int,const void*,int,void*);
#define MEM_GET 0x00220404UL
#define MEM_FREE 0x00220408UL
#define ITE_RUN 0x00232008UL
#define OV_ON 0x00229c44
#define OV_OFF 0x00229c48
#define OV_NEW 0x00229c4c
#define OV_DEL 0x00229c50
#define OV_FRAME 0x00229c54
#define OV_SET 0x00229c74
#define OV_KEY 0x00229c5c
DWORD GetPixel(HDC,int,int);
typedef struct {DWORD handle;BYTE*virt;DWORD phys,size,flags,region,x[2];} HW_MEM;        /* flags 8 = bez pamieci podrecznej; region 1 = pula obrazu */
static HANDLE hw_pool=INVALID_HANDLE_VALUE,hw_ite=INVALID_HANDLE_VALUE,hw_go,hw_end;static HW_MEM hw_yuv,hw_rgb[2];static DWORD hw_tab[232],hw_plane[8];
static BOOL hw_on,hw_plane_on,hw_scale;static volatile BOOL hw_busy,hw_hidden,hw_fail;static volatile DWORD hw_show;static DWORD hw_w,hw_h,hw_k,hw_ms,hw_max,hw_n,hw_t,hw_late;
static BOOL hw_get(HW_MEM*m,DWORD n){DWORD i;for(i=0;i<8;i++)((DWORD*)m)[i]=0;m->size=n;m->flags=8;m->region=1;return DeviceIoControl(hw_pool,MEM_GET,m,32,0,0,0,0)&&m->phys&&m->virt;}
static void hw_put(HW_MEM*m){if(m->handle)DeviceIoControl(hw_pool,MEM_FREE,m,32,0,0,0,0);m->handle=0;}
static int hw_esc(int code,int n,const void*p){HDC dc=GetDC(0);int r=dc?ExtEscape(dc,code,n,p,0,0):0;if(dc)ReleaseDC(0,dc);return r;}
/* Klucz koloru: nakladke (tryb 3 w winctrl2) widac tylko tam, gdzie okno pod nia ma kolor klucza z rejestru radia (ColorKey, 0x101000). Fabryczny renderer
 * czyta go tym samym wywolaniem i maluje nim swoje okno. test version tego nie robil: uklad rysowal, a na ekranie nie bylo nic widac. Okna radia nad obrazem
 * (glosnosc, komunikaty) maja inny kolor, wiec zostaja widoczne. */
static HBRUSH hw_brush;
static void hw_paint(HDC dc){RECT r;r.left=r.top=0;r.right=W;r.bottom=H;if(hw_brush)FillRect(dc,&r,hw_brush);}
static void hw_pixel(const char*when){HDC dc=GetDC(0);DWORD c;if(!dc)return;c=GetPixel(dc,W/2,H/2);ReleaseDC(0,dc);text("kolor okna ");text(when);text(": ");num(c&255);text("/");num(c>>8&255);text("/");num(c>>16&255);nl();}
static BOOL hw_key(void){
 DWORD k[2];HDC dc=GetDC(0);int r;k[0]=k[1]=0;if(!dc)return FALSE;r=ExtEscape(dc,OV_KEY,0,0,8,k);ReleaseDC(0,dc);
 text("klucz koloru nakladki: wynik ");num((DWORD)r);text(", kolor ");num(k[0]>>16&255);text("/");num(k[0]>>8&255);text("/");num(k[0]&255);nl();if(r<=0)k[0]=0x00101000UL;
 hw_brush=CreateSolidBrush((k[0]>>16&255)|(k[0]&0xff00)|(k[0]&255)<<16);if(!hw_brush)return FALSE;      /* rejestr: RRGGBB, pedzel: BBGGRR */
 dc=GetDC(win);if(!dc)return FALSE;hw_paint(dc);ReleaseDC(win,dc);hw_pixel("po zamalowaniu");return TRUE;
}
/* Tabela dla obrazu w x h rozciagnietego na caly ekran. Filtr: 32 fazy, 4 wagi po 8 bitow (suma 64), zwykla interpolacja liniowa. */
static void hw_setup(DWORD w,DWORD h){
 static const WORD csc[13]={0x4a7,0,0x662,0x4a7,0x1191,0x1340,0x4a7,0x811,0,0xf211,0x879,0xeeb3,0};      /* BT.601, zakres 16-235 */
 DWORD i,k,x=(w<<16)/W,y=(h<<16)/H,*t=hw_tab;if(x&0xffff)x=(x+4)&~3UL;if(y&0xffff)y=(y+4)&~3UL;
 for(i=0;i<232;i++)t[i]=0;
 t[0]=0x050903a0UL;t[2]=x;t[3]=y;t[4]=w==W&&h==H;
 for(k=0;k<6;k++)for(i=0;i<32;i++)t[5+32*k+i]=(2*i)<<16|(64-2*i)<<8;
 for(i=0;i<13;i++)t[0x314/4+i]=csc[i];
 t[0x348/4]=0x400;t[0x34c/4]=h<<16|w;t[0x350/4]=hw_yuv.phys;t[0x354/4]=w;t[0x358/4]=hw_yuv.phys+w*h;t[0x360/4]=hw_yuv.phys+w*h*5/4;t[0x35c/4]=t[0x364/4]=w/2;
 t[0x368/4]=8;t[0x36c/4]=H;t[0x374/4]=W*2;t[0x37c/4]=1;hw_w=w;hw_h=h;
}
/* Watek rysowania: czeka na uklad, a dekoder w tym czasie liczy nastepna klatke. hw_show: 0 = proba bez pokazywania. */
static DWORD hw_thread(void*x){
 (void)x;for(;;){DWORD t,f[3];WaitForSingleObject(hw_go,0xffffffffUL);t=GetTickCount();
  if(!DeviceIoControl(hw_ite,ITE_RUN,hw_tab,0x3a0,0,0,0,0))hw_fail=TRUE;
  else if(hw_show&&!hw_hidden){f[0]=1;f[1]=0;f[2]=hw_tab[0x370/4];hw_esc(OV_FRAME,12,f);
   if(!hw_plane_on||t-hw_t>1000){DWORD one=1;hw_t=t;hw_plane_on=TRUE;hw_esc(OV_ON,4,&one);if(hw_hidden)hw_esc(OV_OFF,4,&one);}}      /* co sekunde: sterownik odmawia, gdy wlaczona jest kamera cofania */
  t=GetTickCount()-t;hw_ms+=t;hw_n++;if(t>hw_max)hw_max=t;
  hw_busy=FALSE;EventModify(hw_end,3);}
}
static BOOL hw_wait(DWORD ms){DWORD t=GetTickCount();while(hw_busy){if(GetTickCount()-t>ms)return FALSE;WaitForSingleObject(hw_end,5);}return !hw_fail;}
static BOOL hw_run(DWORD shown_){hw_k^=1;hw_tab[0x370/4]=hw_rgb[hw_k].phys;hw_show=shown_;hw_busy=TRUE;return EventModify(hw_go,3);}
/* Proba: ten sam wzor liczony przez uklad i przez procesor, 400 punktow. Przy skalowaniu wzor jest gladki, wiec porownanie tez ma sens. */
static BYTE hw_y(DWORD x,DWORD y){return (BYTE)(24+(x*160+y*40)/800);}
static BYTE hw_u(DWORD x,DWORD y){return (BYTE)(60+x*130/800+(y&0));}
static BYTE hw_v(DWORD x,DWORD y){return (BYTE)(70+y*110/480+(x&0));}
static BOOL hw_check(DWORD w,DWORD h){
 DWORD i,x,y,bad=0;volatile DWORD*o;hw_setup(w,h);
 for(y=0;y<h;y++)for(o=(volatile DWORD*)(hw_yuv.virt+y*w),x=0;x<w;x+=4)*o++=hw_y(x*W/w,y*H/h)|hw_y((x+1)*W/w,y*H/h)<<8|hw_y((x+2)*W/w,y*H/h)<<16|(DWORD)hw_y((x+3)*W/w,y*H/h)<<24;
 for(i=0;i<2;i++)for(y=0;y<h/2;y++)for(o=(volatile DWORD*)(hw_yuv.virt+w*h+i*(w*h/4)+y*(w/2)),x=0;x<w/2;x+=4){BYTE b[4];DWORD j;for(j=0;j<4;j++)b[j]=i?hw_v((x+j)*2*W/w,y*2*H/h):hw_u((x+j)*2*W/w,y*2*H/h);*o++=b[0]|b[1]<<8|b[2]<<16|(DWORD)b[3]<<24;}
 for(i=0;i<2;i++){hw_run(0);if(!hw_wait(1000)){text("uklad graficzny nie odpowiada");nl();return FALSE;}}      /* oba bufory */
 for(i=0;i<400;i++){DWORD p,q;int l,U,V,a,b,c;x=8+(i*197)%(W-16);y=8+(i*101)%(H-16);p=((volatile WORD*)hw_rgb[i&1].virt)[y*W+x];
  l=ty[hw_y(x,y)];U=hw_u(x&~1UL,y&~1UL);V=hw_v(x&~1UL,y&~1UL);q=r5[384+l+rv[V]]|g6[384+l-gu[U]-gv[V]]|b5[384+l+bu[U]];
  a=(int)(p>>11)-(int)(q>>11);b=(int)(p>>5&63)-(int)(q>>5&63);c=(int)(p&31)-(int)(q&31);
  if(a>1||a<-1||b>2||b<-2||c>1||c<-1){if(bad++<6){text("  punkt ");num(x);text(",");num(y);text(": uklad ");num(p>>11);text("/");num(p>>5&63);text("/");num(p&31);text(" procesor ");num(q>>11);text("/");num(q>>5&63);text("/");num(q&31);nl();}}}
 text("proba ukladu graficznego ");num(w);text("x");num(h);text(": zlych punktow ");num(bad);text(" z 400, ms na klatke ");num(hw_ms/(hw_n?hw_n:1));nl();return !bad;
}
static BOOL hw_init(void){
 HANDLE t;DWORD c[8];static const DWORD first[8]={1,0,0x0c000000UL,0x03000000UL};DWORD i;
 hw_pool=CreateFileW(L"MEM1:",GENERIC_READ|GENERIC_WRITE,0,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);hw_ite=CreateFileW(L"ITE1:",GENERIC_READ|GENERIC_WRITE,0,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
 if(hw_pool==INVALID_HANDLE_VALUE||hw_ite==INVALID_HANDLE_VALUE){text("brak sterownika ukladu graficznego");nl();goto no;}
 if(!hw_get(&hw_yuv,W*H*3/2)||!hw_get(&hw_rgb[0],W*H*2)||!hw_get(&hw_rgb[1],W*H*2)){text("brak pamieci obrazu");nl();goto no;}
 hw_go=CreateEventW(0,FALSE,FALSE,0);hw_end=CreateEventW(0,FALSE,FALSE,0);t=hw_go&&hw_end?CreateThread(0,0,(void*)hw_thread,0,0,0):0;if(!t)goto no;
 CloseHandle(t);
 if(live->geometry==4)hw_scale=TRUE;                               /* uslugi: ten uklad przeszedl juz probe po wlaczeniu radia */
 else{if(!hw_check(W,H))goto no;
  hw_scale=hw_check(640,384);}
 for(i=0;i<8;i++)c[i]=first[i];                                    /* kolejnosc jak w fabrycznym rendererze */
 hw_esc(OV_SET,32,c);if(hw_esc(OV_NEW,32,c)<=0){text("brak nakladki");nl();goto no;}
 c[2]=0xcc000000UL|(W-1)<<11|(H-1);                                /* RGB565, najwyzsze pierwszenstwo: wartosc z auta przy Android Auto (0xCC18F9DF) */c[3]=0x03000000UL|(W*2)<<8;for(i=0;i<8;i++)hw_plane[i]=c[i];
 {DWORD f[3];f[0]=1;f[1]=1;f[2]=hw_rgb[hw_k].phys;hw_esc(OV_FRAME,12,f);}
 if(hw_esc(OV_SET,32,c)<=0){text("nakladka nie przyjela rozmiaru");nl();hw_esc(OV_DEL,32,c);goto no;}
 if(!hw_key()){text("brak koloru klucza");nl();hw_esc(OV_DEL,32,c);goto no;}
 hw_ms=hw_n=hw_max=0;hw_w=0;hw_on=TRUE;text("rysuje uklad graficzny");nl();return TRUE;
no:hw_stop();return FALSE;
}
/* Kopiuje do pamieci ukladu pasy zmienionych kwadratow 16x16 i zleca klatke. FALSE = uklad nie dziala, dalej GDI. */
static BOOL hw_frame(const AVFrame*f){
 int w=f->width&~1,h=f->height&~1,nx=(w+15)/16,ny=(h+15)/16,i,x,e,j,all=0;DWORD t=GetTickCount(),u;
 if(!hw_wait(500)){text("uklad graficzny przestal odpowiadac");nl();return FALSE;}
 u=GetTickCount();hw_late+=u-t;if((DWORD)w!=hw_w||(DWORD)h!=hw_h){hw_setup((DWORD)w,(DWORD)h);all=1;}
 for(i=0;i<ny;i++)for(x=0;x<nx;x=e){e=x+1;tiles_all++;if(!all&&!ff_hy_all&&!near_moved(x,i))continue;
  for(tiles++;e<nx&&(all||ff_hy_all||near_moved(e,i));e++){tiles++;tiles_all++;}
  {int k=x*16,n=(e*16>w?w:e*16)-k,y=i*16,m=h-y<16?h-y:16;
   for(j=0;j<m;j++)memcpy(hw_yuv.virt+(y+j)*w+k,f->data[0]+(y+j)*f->linesize[0]+k,(size_t)n);
   for(j=0;j<m/2;j++){memcpy(hw_yuv.virt+w*h+(y/2+j)*(w/2)+k/2,f->data[1]+(y/2+j)*f->linesize[1]+k/2,(size_t)n/2);memcpy(hw_yuv.virt+w*h*5/4+(y/2+j)*(w/2)+k/2,f->data[2]+(y/2+j)*f->linesize[2]+k/2,(size_t)n/2);}}}
 memset(ff_hy_moved,0,sizeof(ff_hy_moved));ff_hy_all=0;shown++;conv_ms+=GetTickCount()-u;if(shown==30)hw_pixel("po 30 klatkach");return hw_run(1);
}
/* Watek okna, gdy obraz ma zniknac: nakladka gasnie od razu. */
static void hw_hide(void){DWORD one=1;hw_hidden=TRUE;if(hw_on)hw_esc(OV_OFF,4,&one);}
static void hw_stop(void){
 if(hw_on){hw_hide();hw_wait(500);{DWORD one=1;hw_esc(OV_OFF,4,&one);}hw_esc(OV_DEL,32,hw_plane);Sleep(20);blit_ms+=hw_ms;}
 hw_on=FALSE;if(!hw_busy){hw_put(&hw_yuv);hw_put(&hw_rgb[0]);hw_put(&hw_rgb[1]);}      /* zadanie w toku: pamiec zostaje, zeby uklad nie pisal po cudzej */
}
