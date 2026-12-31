/* The voice button on the steering wheel. In Polish the radio's own assistant does not work: Lisa beeps and shows a window (popup 0x3BA) for 5 s. With a phone in
 * Android Auto or CarPlay the button starts the assistant of that phone instead. Lisa tells nobody about the button; the window is seen in its memory, bit 0x80
 * at 0x000E2394 (read only). During a call, with the camera or another message on the screen Lisa ignores the button, and so do we.
 * The window is closed early in the radio's own way: its timer 0x3D runs out now instead of after 5 s (a posted WM_TIMER with Lisa's own timer procedure).
 * Lisa shows the window first, then beeps and only then starts the timer (its mark at 0x000E4B50); before that she ignores the message. test version sent it at once and
 * the window stayed for 5.5 s every time (car 2026-12-29), so now it waits for the mark. When it does nothing, the window goes away by itself.
 * When the radio shows a screen of its own, the picture of the phone comes as with MAP: 0x304D, "show the map" of the radio's assistant. */
#define VR_WORD 0x000E2394UL
#define VR_PROC 0x00053BFCUL                                       /* Lisa's timer procedure begins with 0x27BDFFC0; other code there = another Lisa, nothing is sent */
#define VR_MARK 0x000E4B50UL
static BOOL vr_was,vr_show;static DWORD vr_t,vr_n;
NOINLINE static void voice_tick(void){
 NAVCTL*p=cp_on()?cp:ctl;DWORD v=0;BOOL on;HWND l;
 if(p->state!=CAR_LIVE){vr_was=vr_show=FALSE;return;}
 on=lisa_read(VR_WORD,&v)&&(v&0x80);l=lisa();
 if(on&&vr_was&&vr_n&&lisa_read(VR_MARK,&v)&&v==1){if(vr_n%6==2&&l)PostMessageW(l,WM_TIMER,0x3D,(LPARAM)VR_PROC);if(++vr_n>14)vr_n=0;}      /* a tick after the mark, then twice more */
 if(on==vr_was)return;
 vr_was=on;
 if(on){
  vr_t=GetTickCount();vr_show=TRUE;p->voice++;
  vr_n=on=lisa_read(VR_PROC,&v)&&v==0x27BDFFC0UL;
  if(nav_on&&(menu||music))nav_show();
  note(p==cp?L"Voice button: CarPlay asked to start Siri":L"Voice button: sent to Android Auto");if(!on)note(L"Voice button: the radio's window can not be closed early");
 }else if(vr_show){
  WCHAR s[90];vr_show=FALSE;on=nav_on||(l&&PostMessageW(l,0x8064,(8UL<<16)|0x304DUL,0));
  s[0]=0;wcat(s,L"Voice button: the radio's window closed after ms ");wdec(s,GetTickCount()-vr_t);if(!nav_on)wcat(s,on?L", map screen asked for":L", map screen FAILED");note(s);
 }
}
