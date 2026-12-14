/* Minimal CE 32-bit ABI declarations for these diagnostic programs ONLY.
   No CRT, no SDK compatibility claim. */
#ifndef HY_CE_H
#define HY_CE_H
#include <stddef.h>
typedef wchar_t WCHAR;
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef BYTE *LPBYTE;
typedef int BOOL;
typedef void *HANDLE,*HKEY,*HMODULE,*HDC;
typedef void (*FARPROC)(void);
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_NO_MORE_FILES 18
#define ERROR_NO_MORE_ITEMS 259
#define ERROR_FILE_EXISTS 80
#define ERROR_ALREADY_EXISTS 183
#define KEY_READ 0x20019
#define REG_SZ 1
#define REG_EXPAND_SZ 2
#define REG_DWORD 4
#define REG_MULTI_SZ 7
#define HKEY_LOCAL_MACHINE ((HKEY)0x80000002UL)
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1
#define FILE_ATTRIBUTE_NORMAL 128
#define MB_OK 0
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define HORZRES 8
#define VERTRES 10
#define BITSPIXEL 12
#define PLANES 14
#define RASTERCAPS 38
#define TECHNOLOGY 2
/* CE has dwOID, not the desktop cAlternateFileName. */
typedef struct {DWORD dwLowDateTime,dwHighDateTime;} FILETIME;
typedef struct {DWORD dwFileAttributes;FILETIME ftCreationTime,ftLastAccessTime,ftLastWriteTime;DWORD nFileSizeHigh,nFileSizeLow,dwOID; WCHAR cFileName[MAX_PATH];} WIN32_FIND_DATAW;
typedef struct {WORD wProcessorArchitecture,wReserved;DWORD dwPageSize;void *lpMinimumApplicationAddress,*lpMaximumApplicationAddress;DWORD dwActiveProcessorMask,dwNumberOfProcessors,dwProcessorType,dwAllocationGranularity;WORD wProcessorLevel,wProcessorRevision;} SYSTEM_INFO;
typedef struct {DWORD dwLength,dwMemoryLoad,dwTotalPhys,dwAvailPhys,dwTotalPageFile,dwAvailPageFile,dwTotalVirtual,dwAvailVirtual;} MEMORYSTATUS;
typedef struct {DWORD dwOSVersionInfoSize,dwMajorVersion,dwMinorVersion,dwBuildNumber,dwPlatformId;WCHAR szCSDVersion[128];} OSVERSIONINFO;
_Static_assert(sizeof(WCHAR)==2 && sizeof(DWORD)==4 && sizeof(void*)==4,"32-bit CE ABI");
_Static_assert(sizeof(SYSTEM_INFO)==36 && offsetof(SYSTEM_INFO,wProcessorLevel)==32,"SYSTEM_INFO");
_Static_assert(sizeof(MEMORYSTATUS)==32 && sizeof(OSVERSIONINFO)==276,"CE version/memory ABI");
_Static_assert(sizeof(WIN32_FIND_DATAW)==560 && offsetof(WIN32_FIND_DATAW,cFileName)==40,"CE find data ABI");
LONG RegQueryValueExW(HKEY,const WCHAR*,DWORD*,DWORD*,LPBYTE,DWORD*);
LONG RegOpenKeyExW(HKEY,const WCHAR*,DWORD,DWORD,HKEY*);
LONG RegEnumKeyExW(HKEY,DWORD,WCHAR*,DWORD*,DWORD*,WCHAR*,DWORD*,FILETIME*);
LONG RegCloseKey(HKEY);
HANDLE FindFirstFileW(const WCHAR*,WIN32_FIND_DATAW*); BOOL FindNextFileW(HANDLE,WIN32_FIND_DATAW*); BOOL FindClose(HANDLE);
DWORD GetLastError(void);DWORD GetFileAttributesW(const WCHAR*); HMODULE GetModuleHandleW(const WCHAR*); FARPROC GetProcAddressW(HMODULE,const WCHAR*);
#define GetProcAddress GetProcAddressW
HDC GetDC(void*);int GetDeviceCaps(HDC,int);int ReleaseDC(void*,HDC);
DWORD GetModuleFileNameW(HMODULE,WCHAR*,DWORD);HANDLE CreateFileW(const WCHAR*,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);BOOL WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);BOOL CloseHandle(HANDLE);
BOOL GetVersionExW(OSVERSIONINFO*);void GetSystemInfo(SYSTEM_INFO*);void GlobalMemoryStatus(MEMORYSTATUS*);int GetSystemMetrics(int);int MessageBoxW(void*,const WCHAR*,const WCHAR*,unsigned);BOOL TerminateProcess(HANDLE,unsigned);
/* Same pseudo-handle and API as the device-tested MSVC binary. */
#define ExitProcess(code) ((void)TerminateProcess((HANDLE)0x42,(code)))
#endif
