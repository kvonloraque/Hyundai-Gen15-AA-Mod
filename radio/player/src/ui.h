#ifndef D19_UI
#define D19_UI
#include "windows.h"
typedef HANDLE HWND;typedef HANDLE HBRUSH;typedef unsigned int UINT;typedef DWORD WPARAM;typedef LONG LPARAM;typedef LONG LRESULT;
typedef struct {LONG x,y;} POINT;
typedef struct {LONG left,top,right,bottom;} RECT;
typedef struct {HWND hwnd;UINT message;WPARAM wParam;LPARAM lParam;DWORD time;POINT pt;} MSG;
typedef struct {HDC hdc;BOOL erase;RECT paint;BOOL restore,inc;BYTE reserved[32];} PAINTSTRUCT;
typedef LRESULT(*WNDPROC)(HWND,UINT,WPARAM,LPARAM);
typedef struct {UINT style;WNDPROC proc;int clsExtra,wndExtra;HMODULE instance;HANDLE icon,cursor;HBRUSH background;const WCHAR*menu,*name;} WNDCLASS;
typedef struct {DWORD cb;WCHAR*reserved,*desktop,*title;DWORD x,y,cx,cy,charsX,charsY,fill,flags;WORD show,reserved2;BYTE*reserved3;HANDLE in,out,err;} STARTUPINFO;
typedef struct {HANDLE process,thread;DWORD pid,tid;} PROCESS_INFORMATION;
_Static_assert(sizeof(MSG)==28&&sizeof(WNDCLASS)==40&&sizeof(PAINTSTRUCT)==64,"GUI ABI");
_Static_assert(sizeof(STARTUPINFO)==68&&sizeof(PROCESS_INFORMATION)==16,"process ABI");
WORD RegisterClassW(const WNDCLASS*);
HWND CreateWindowExW(DWORD,const WCHAR*,const WCHAR*,DWORD,int,int,int,int,HWND,HANDLE,HMODULE,void*);
LRESULT DefWindowProcW(HWND,UINT,WPARAM,LPARAM);
BOOL GetMessageW(MSG*,HWND,UINT,UINT);BOOL TranslateMessage(const MSG*);LRESULT DispatchMessageW(const MSG*);
HDC BeginPaint(HWND,PAINTSTRUCT*);BOOL EndPaint(HWND,const PAINTSTRUCT*);
BOOL GetClientRect(HWND,RECT*);int FillRect(HDC,const RECT*,HBRUSH);HBRUSH CreateSolidBrush(DWORD);BOOL DeleteObject(HANDLE);
DWORD SetTextColor(HDC,DWORD);int SetBkMode(HDC,int);int DrawTextW(HDC,const WCHAR*,int,RECT*,UINT);
UINT SetTimer(HWND,UINT,UINT,void*);BOOL KillTimer(HWND,UINT);BOOL InvalidateRect(HWND,const RECT*,BOOL);
BOOL DestroyWindow(HWND);void PostQuitMessage(int);BOOL ShowWindow(HWND,int);BOOL UpdateWindow(HWND);
BOOL SetWindowPos(HWND,HWND,int,int,int,int,UINT);
DWORD GetTickCount(void);HMODULE LoadLibraryW(const WCHAR*);BOOL FreeLibrary(HMODULE);
BOOL FlushFileBuffers(HANDLE);BOOL ReadFile(HANDLE,void*,DWORD,DWORD*,void*);
const WCHAR*GetCommandLineW(void);DWORD WaitForSingleObject(HANDLE,DWORD);BOOL GetExitCodeProcess(HANDLE,DWORD*);
BOOL CreateProcessW(const WCHAR*,WCHAR*,void*,void*,BOOL,DWORD,void*,const WCHAR*,STARTUPINFO*,PROCESS_INFORMATION*);
#define WM_DESTROY 2
#define WM_CLOSE 16
#define WM_PAINT 15
#define WM_TIMER 275
#define WM_LBUTTONUP 514
#define WS_VISIBLE 0x10000000UL
#define WS_POPUP 0x80000000UL
#define MB_YESNO 4
#define IDYES 6
#define GENERIC_READ 0x80000000UL
#define OPEN_EXISTING 3
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define RGB(r,g,b) ((DWORD)(r)|((DWORD)(g)<<8)|((DWORD)(b)<<16))
#endif
