/* Control block shared by the NAV/MAP launcher (HyundaiNav.exe) and the music player (HyundaiMuzyka.exe).
 * Named memory, created by whoever comes first; every field has one writer (noted). */
#ifndef MUZCTL_H
#define MUZCTL_H
#define MUZCTL_NAME L"HyundaiMuzCtl1"
#define MUZCTL_MAGIC 0x315A554DUL
#define MUZ_EXE L"\\Storage Card\\HyundaiMuzyka\\HyundaiMuzyka.exe"
#define MUZ_CLASS L"HyundaiMuzyka"
typedef struct {
 volatile DWORD magic;
 volatile DWORD want_visible;        /* launcher: 1 = the player belongs on the screen now */
 volatile DWORD req_hide;            /* player: counter - "back to the radio" pressed */
 volatile DWORD req_menu;            /* player: counter - "Menu" pressed (the launcher's menu) */
 volatile DWORD beat;                /* player: GetTickCount of its last timer tick */
 volatile DWORD playing;             /* player: 1 = music is playing */
 volatile DWORD cmd_play,done_play;  /* launcher / player: counters - "play" chosen on the sound screen, done (also when the player starts later) */
 volatile DWORD cmd_pause;           /* launcher: counter - another source chosen: pause and leave the radio's source alone */
 volatile DWORD mix;                 /* launcher: 1 = together with the others */
 volatile DWORD gain;                /* launcher: volume in percent + 1 (0 = not set = 100 %) */
 volatile DWORD mixing;              /* player: 1 = its own "Mix" button is on */
 volatile DWORD req_sound;           /* player: counter - "Sound" pressed (the launcher's sound screen; its Back returns to the player) */
 DWORD reserved[3];
} MUZCTL;
#endif
