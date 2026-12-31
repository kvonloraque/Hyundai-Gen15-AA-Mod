/* HyundaiMuzyka: declarations and small helpers (no CRT). Built with zig clang for WinCE MIPS II. */
#ifndef MUZ_UTIL_H
#define MUZ_UTIL_H
#include "ui.h"
#include <stdlib.h>
#include <string.h>
#include "muzctl.h"
#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
BOOL PostMessageW(HWND,UINT,WPARAM,LPARAM);HWND FindWindowW(const WCHAR*,const WCHAR*);BOOL SetForegroundWindow(HWND);
BOOL DeleteFileW(const WCHAR*);BOOL CopyFileW(const WCHAR*,const WCHAR*,BOOL);BOOL CreateDirectoryW(const WCHAR*,void*);BOOL MoveFileW(const WCHAR*,const WCHAR*);
DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);DWORD GetFileSize(HANDLE,DWORD*);void Sleep(DWORD);
HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const WCHAR*);void*MapViewOfFile(HANDLE,DWORD,DWORD,DWORD,DWORD);
HANDLE CreateThread(void*,DWORD,DWORD(*)(void*),void*,DWORD,DWORD*);BOOL SetThreadPriority(HANDLE,int);
typedef struct {DWORD lo,hi;} ULI_;
BOOL GetDiskFreeSpaceExW(const WCHAR*,ULI_*,ULI_*,ULI_*);
typedef struct {WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds;} SYSTEMTIME;
void GetLocalTime(SYSTEMTIME*);
#define CREATE_ALWAYS 2
#define OPEN_ALWAYS 4
#define WM_LBUTTONDOWN 0x201
#define WM_MOUSEMOVE 0x200
#define WM_APP 0x8000
#define CE_PRIO_ABOVE_NORMAL 2      /* Windows CE: 0 time critical .. 3 normal */

/* ---- text ---- */
static DWORD wlen(const WCHAR*s){DWORD n=0;while(s[n])n++;return n;}
static void wcpy(WCHAR*d,const WCHAR*s){while((*d++=*s++)!=0);}
static void wcat(WCHAR*d,const WCHAR*s){wcpy(d+wlen(d),s);}
static void wncpy(WCHAR*d,const WCHAR*s,DWORD max){DWORD i=0;if(!max)return;while(s[i]&&i+1<max){d[i]=s[i];i++;}d[i]=0;}
static void wdec(WCHAR*d,DWORD n){WCHAR r[12];DWORD i=0;do{r[i++]=(WCHAR)(L'0'+n%10);n/=10;}while(n);d+=wlen(d);while(i)*d++=r[--i];*d=0;}
static void wdec2(WCHAR*d,DWORD n){if(n<10)wcat(d,L"0");wdec(d,n);}
static WCHAR wlow(WCHAR c){
 if(c>=L'A'&&c<=L'Z')return (WCHAR)(c+32);
 if(c>=0xC0&&c<=0xDE&&c!=0xD7)return (WCHAR)(c+32);
 if(c>=0x100&&c<0x138&&!(c&1))return (WCHAR)(c+1);        /* Latin Extended-A pairs (Polish letters among them) */
 if(c>=0x139&&c<0x149&&(c&1))return (WCHAR)(c+1);          /* L-stroke, N-acute... */
 if(c>=0x14A&&c<0x178&&!(c&1))return (WCHAR)(c+1);
 if(c>=0x179&&c<0x17F&&(c&1))return (WCHAR)(c+1);          /* Z-acute, Z-dot... */
 return c;
}
static BOOL wends(const WCHAR*s,const WCHAR*tail){DWORD a=wlen(s),b=wlen(tail),i;if(a<b)return FALSE;for(i=0;i<b;i++)if(wlow(s[a-b+i])!=wlow(tail[i]))return FALSE;return TRUE;}
/* "Natural" order: case does not matter, numbers compare by value ("2 x" before "10 x"). */
static int wnat(const WCHAR*a,const WCHAR*b){
 for(;;){
  if(!*a||!*b)return *a?1:*b?-1:0;
  if(*a>=L'0'&&*a<=L'9'&&*b>=L'0'&&*b<=L'9'){
   const WCHAR*x=a,*y=b;DWORD la,lb;
   while(*x==L'0'&&x[1]>=L'0'&&x[1]<=L'9')x++;
   while(*y==L'0'&&y[1]>=L'0'&&y[1]<=L'9')y++;
   for(la=0;x[la]>=L'0'&&x[la]<=L'9';la++);
   for(lb=0;y[lb]>=L'0'&&y[lb]<=L'9';lb++);
   if(la!=lb)return la<lb?-1:1;
   for(;la;la--,x++,y++)if(*x!=*y)return *x<*y?-1:1;
   a=x;b=y;continue;
  }
  {WCHAR p=wlow(*a),q=wlow(*b);if(p!=q)return p<q?-1:1;}
  a++;b++;
 }
}
static void ms_text(WCHAR*d,DWORD ms){DWORD s=ms/1000;if(s>=3600){wdec(d,s/3600);wcat(d,L":");wdec2(d,s/60%60);}else wdec(d,s/60);wcat(d,L":");wdec2(d,s%60);}

/* ---- log (UTF-16 with BOM, appended, restarted above 500 KB) ---- */
static HANDLE logh=INVALID_HANDLE_VALUE;
static void log_open(const WCHAR*p){
 DWORD w;static const WCHAR bom=0xfeff;
 logh=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
 if(logh==INVALID_HANDLE_VALUE)return;
 if(GetFileSize(logh,0)>500000){CloseHandle(logh);logh=CreateFileW(p,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(logh==INVALID_HANDLE_VALUE)return;}
 if(SetFilePointer(logh,0,0,2)==0)WriteFile(logh,&bom,2,&w,0);
}
static void note(const WCHAR*s){
 WCHAR t[48];DWORD w;SYSTEMTIME st;
 if(logh==INVALID_HANDLE_VALUE)return;
 GetLocalTime(&st);t[0]=0;wdec2(t,st.wHour);wcat(t,L":");wdec2(t,st.wMinute);wcat(t,L":");wdec2(t,st.wSecond);
 wcat(t,L" [");wdec(t,GetTickCount());wcat(t,L"] ");
 WriteFile(logh,t,wlen(t)*2,&w,0);WriteFile(logh,s,wlen(s)*2,&w,0);WriteFile(logh,L"\r\n",4,&w,0);FlushFileBuffers(logh);
}
static void note2(const WCHAR*a,const WCHAR*b){WCHAR s[400];s[0]=0;wncpy(s,a,120);wcat(s,L" ");{DWORD n=wlen(s);wncpy(s+n,b,400-n);}note(s);}
static void noten(const WCHAR*a,DWORD n){WCHAR s[160];s[0]=0;wncpy(s,a,140);wdec(s,n);note(s);}
#endif
