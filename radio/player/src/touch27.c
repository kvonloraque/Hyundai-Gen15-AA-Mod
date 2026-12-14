/* Local single-pointer coordinates for a future AA input channel; no packets
 * are sent to a phone. Runs in a separate process after all movie children. */
static DWORD touch_start,touch_events,touch_target;static BOOL touch_down;
__attribute__((noinline)) BOOL touch_map(LONG x,LONG y,LONG w,LONG h,DWORD*ox,DWORD*oy){if(w<2||h<2||x<0||y<0||x>=w||y>=h)return FALSE;*ox=(DWORD)x*799/(DWORD)(w-1);*oy=(DWORD)y*479/(DWORD)(h-1);return TRUE;}
static void touch_center(const RECT*r,DWORD n,LONG*x,LONG*y){LONG w=r->right-r->left,h=r->bottom-r->top;*x=(n==1||n==3)?w-65:n==4?w/2:65;*y=(n==2||n==3)?h-65:n==4?h/2:100;}
static LRESULT touch_proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){RECT r;LONG x,y,cx,cy;DWORD ax,ay;(void)wp;
 if(msg==WM_TIMER&&GetTickCount()-touch_start>=20000){field(L"Touch automatic close: ",1);DestroyWindow(w);return 0;}
 if(msg==513||msg==WM_LBUTTONUP){x=(short)(DWORD)lp;y=(short)((DWORD)lp>>16);GetClientRect(w,&r);if(msg==513)touch_down=TRUE;
  if(touch_events<64&&touch_map(x,y,r.right-r.left,r.bottom-r.top,&ax,&ay)){field(L"Local touch event: ",touch_events++);field(L"Local phase (0=down,1=up): ",msg==WM_LBUTTONUP);field(L"Client X: ",(DWORD)x);field(L"Client Y: ",(DWORD)y);field(L"AA surface X (0..799), not transmitted: ",ax);field(L"AA surface Y (0..479), not transmitted: ",ay);flush();}
  if(msg==WM_LBUTTONUP&&touch_down){touch_down=FALSE;if(y<48){DestroyWindow(w);return 0;}if(touch_target<5){touch_center(&r,touch_target,&cx,&cy);if(x>=cx-45&&x<=cx+45&&y>=cy-45&&y<=cy+45){touch_target++;field(L"Touch targets completed: ",touch_target);flush();InvalidateRect(w,0,TRUE);if(touch_target==5){DestroyWindow(w);return 0;}}}}return 0;}
 if(msg==WM_CLOSE){DestroyWindow(w);return 0;}
 if(msg==WM_DESTROY){KillTimer(w,1);field(L"Local touch events captured: ",touch_events);field(L"Local touch targets completed: ",touch_target);add(L"No phone connected and no AA input packets transmitted by this test.\r\n");flush();PostQuitMessage(0);return 0;}
 if(msg==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);HBRUSH bg=CreateSolidBrush(0),target=CreateSolidBrush(0x0000cc44);RECT box;GetClientRect(w,&r);if(bg){FillRect(dc,&r,bg);DeleteObject(bg);}box=r;box.bottom=48;SetTextColor(dc,0x00ffffff);SetBkMode(dc,1);DrawTextW(dc,L"ZAMKNIJ - dotknij pasek (auto: 20 s)",-1,&box,0);box.top=50;box.bottom=80;DrawTextW(dc,L"Dotknij 5 kolejnych zielonych kwadratow",-1,&box,0);if(touch_target<5){touch_center(&r,touch_target,&cx,&cy);box=(RECT){cx-35,cy-35,cx+35,cy+35};if(target)FillRect(dc,&box,target);}if(target)DeleteObject(target);EndPaint(w,&ps);return 0;}
 return DefWindowProcW(w,msg,wp,lp);
}
static void touch_main(void){WNDCLASS wc;HWND w;MSG msg;zero(&wc,sizeof(wc));wc.proc=touch_proc;wc.instance=GetModuleHandleW(0);wc.name=L"HyundaiDiag27Touch";if(!RegisterClassW(&wc))return;
 w=CreateWindowExW(0,wc.name,L"AA input - lokalny test dotyku",WS_VISIBLE|0x02c80000,20,20,740,400,0,0,wc.instance,0);if(!w)return;touch_start=GetTickCount();if(!SetTimer(w,1,100,0)){DestroyWindow(w);return;}ShowWindow(w,5);UpdateWindow(w);while(GetMessageW(&msg,0,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
}
