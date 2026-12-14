/* Status block of HyundaiTlo.exe (screen backgrounds), read by the launcher. One writer: HyundaiTlo.exe. */
#ifndef TLOCTL_H
#define TLOCTL_H
#define TLOCTL_NAME L"HyundaiTloCtl1"
typedef struct {
 volatile DWORD seq;            /* +1 after every new msg (the launcher copies it to nav_log.txt) */
 volatile DWORD choice;         /* 'A'-'E' or '0' (factory) */
 volatile DWORD loaded,painted; /* bitmaps in memory / already carrying the choice */
 volatile DWORD error;          /* 0 = none */
 volatile DWORD ready;          /* 1 = everything loaded so far carries the choice, common bitmaps loaded early */
 DWORD reserved[2];
 WCHAR msg[112];
} TLOCTL;
#endif
