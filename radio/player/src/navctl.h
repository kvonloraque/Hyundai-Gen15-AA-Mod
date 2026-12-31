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
 volatile DWORD muted;               /* launcher: 1 = the user chose another source, the music of this side stays silent (speech is heard) */
 volatile DWORD gain,gain_voice;     /* launcher: volume of the music / of speech in percent + 1 (0 = not set = 100 %) */
 volatile DWORD picture;             /* launcher, CarPlay only: 1 = ask the phone for a 640x384 picture, the radio's graphics unit enlarges it; 2 = 800x480 drawn without the graphics unit (as in test version) */
 volatile DWORD width;               /* service, CarPlay only: width of the picture asked for last (800 or 640), 0 = none yet */
 volatile DWORD music_n;             /* service: counter - music from the phone starts to play (after at least 1.5 s of silence) */
 volatile DWORD music_t;             /* service: GetTickCount of the last piece of music from the phone, 0 = none yet */
 volatile DWORD music_user;          /* service: 1 = that start followed a touch on the picture (the user pressed play), 0 = the phone started by itself */
 volatile DWORD cable;               /* service: 1 = Android Auto straight over the cable, without the phone app (since a test version always when its library is there) */
 volatile DWORD music_bt;            /* launcher: 1 = the phone in Android Auto should send its music over Bluetooth, not over the cable (from its next session) */
 volatile DWORD music_bt_on;         /* service: 1 = the running session was announced that way (no media channel) */
 volatile DWORD voice;               /* launcher: counter - the voice button on the steering wheel was pressed: the phone should start its assistant */
 volatile DWORD spare;
 volatile DWORD night;               /* launcher: 1 = the radio shows its night screens (light sensor or lights of the car): the phone draws a dark map */
 volatile DWORD quiet;               /* service, CarPlay only: 1 = its music arrives, but for 3 s it has been nothing but silence */
 DWORD reserved[2];
} NAVCTL;
#endif
