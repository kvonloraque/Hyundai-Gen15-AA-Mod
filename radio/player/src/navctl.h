/* Stage 2: control block shared by the NAV/MAP launcher (HyundaiNav.exe), the Android Auto service
 * (HyundaiDiag103.exe "car") and the player (HyundaiPlay103.exe "live 1 car"). Named memory, created by whoever
 * comes first; every field has one writer (noted). Built by MSVC and clang; include after windows.h. */
#ifndef NAVCTL_H
#define NAVCTL_H
#define NAVCTL_NAME L"HyundaiNavCtl1"
#define NAVCTL_MAGIC 0x3156414EUL
enum {CAR_NONE,CAR_LOADING,CAR_WAIT_PHONE,CAR_PREPARE,CAR_CONNECTING,CAR_LIVE,CAR_ENDED,CAR_RETRY,CAR_REPLUG,CAR_ERROR};
typedef struct {
 volatile DWORD magic;
 volatile DWORD want_visible;        /* launcher: 1 = the Android Auto picture belongs on the screen now */
 volatile DWORD cmd_start,cmd_end;   /* launcher: counters - connect again / end the session and send the reports */
 volatile DWORD menu_player;         /* player: counter - corner held, show the menu */
 volatile DWORD menu_service;        /* service: counter - the phone asked to leave Android Auto, or no picture */
 volatile DWORD state,detail;        /* service: CAR_*, reason */
 volatile DWORD beat,sessions;       /* service: GetTickCount of its last loop, sessions so far */
 volatile DWORD player;              /* service: 0 none, 1 running, 2 stopping */
 volatile DWORD audio_mode;          /* launcher: 0 = A (music on the Bluetooth output, voice over it), 1 = B (all as navigation voice) */
 volatile DWORD hint;                /* service: counter - "play" pressed while the radio plays another source */
 volatile DWORD clock_mode;          /* launcher: 1 = set the radio's clock from the phone (menu option, off unless the user turns it on) */
 volatile DWORD video_30;            /* launcher: 1 = ask the phone for 30 pictures a second (usual), 0 = 60 (menu option) */
 DWORD reserved[17];
} NAVCTL;
#endif
