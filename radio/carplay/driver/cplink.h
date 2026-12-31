/* Wspolne dla sterownika HyundaiCPLink.dll i programu HyundaiCarPlay.exe. Wszystkie pola DWORD, little-endian. */
#ifndef CPLINK_H
#define CPLINK_H
#define CPL_MAGIC 0x30345043UL          /* "test version" */
#define CPL_ARM     0x00222410UL        /* wejscie: pelna sciezka DLL (UTF-16 z zerem); wyjscie CPL_INFO */
#define CPL_STATE   0x00222414UL        /* wyjscie CPL_INFO */
#define CPL_SEND    0x00222418UL        /* wejscie: DWORD kanal + dane 1..4096; wyjscie CPL_IO */
#define CPL_RECV    0x0022241CUL        /* wejscie: DWORD kanal; wyjscie CPL_IO + dane do 16384 */
#define CPL_CONTROL 0x00222420UL        /* wejscie: 8 B setup + dane OUT; tylko klasa CDC/NCM; wyjscie CPL_IO */
#define CPL_CTLREAD 0x00222424UL        /* wyjscie: CPL_IO + dane ostatniego CPL_CONTROL */
#define CPL_NCMOPEN 0x00222428UL        /* wejscie: DWORD para 0/1; SET_INTERFACE alt 1 i otwarcie kanalow */
#define CPL_RELEASE 0x0022242CUL        /* oddaje telefon fabrycznemu sterownikowi */
#define CPL_REGS    0x00222430UL        /* wejscie: DWORD grupa; wyjscie CPL_IO + pary (adres fizyczny, wartosc); tylko odczyt */
#define CPL_CAL     0x00222438UL        /* wyjscie CPL_IO + CPL_EDGE[]: zmiany FRINDEX i licznika RTC przez ok. 3 ms; tylko odczyt */
#define REGS_MAIN 0                     /* blok sterujacy USB i rejestry EHCI */
#define REGS_SYNOPSYS 1                 /* INSNREG00-03: progi buforow EHCI; na koncu testu */
#define REGS_PERIODIC 3                 /* harmonogram okresowy EHCI z pamieci: pary (adres, wartosc), adres+1 = w ilu ramkach z 1024 */
#define REGS_CLOCKS 2                   /* zegary i licznik RTC (0x119000xx), czasy ekranu (0x150000xx) */
#define CPL_WAKE L"HyundaiCPLinkWake"       /* zdarzenie (auto-reset): zakonczyl sie transfer albo odtwarzacz ma dotyk; zamiast ciaglego odpytywania */
/* faza */
#define PH_IDLE 0                       /* czeka na iPhone'a */
#define PH_SWITCHED 1                   /* 4 konfiguracje: wyslane zadanie 0x52, telefon zglosi sie ponownie */
#define PH_READY 2                      /* konfiguracja z usbmux i NCM aktywna, usbmux otwarty */
#define PH_GONE 3
#define PH_FAILED 4                     /* przejety, ale konfiguracja lub kanal sie nie udaly */
#define PH_RELEASED 5
/* stan kanalu */
#define CH_CLOSED 0
#define CH_READY 1                      /* OUT: mozna wysylac; IN: brak zleconego odczytu */
#define CH_QUEUED 2
#define CH_BUSY 3
#define CH_DONE 4                       /* IN: dane czekaja */
#define CH_ERROR 5
#define CH_MUX_IN 0
#define CH_MUX_OUT 1
#define CH_NCM_IN 2                     /* para p: kanaly 2+2p i 3+2p */
#define CH_NCM_OUT 3
#define CH_NCM_INT 6                    /* powiadomienia NCM pierwszej pary, transfer 16 B */
#define CPL_CHANNELS 7
#define CPL_RXMAX 16384
#define CPL_TXMAX 4096
#define CPL_LOG 64
typedef struct {DWORD state,ep,pipe,open_rc,submits,submit_rc,status,actual,errors;} CPL_CHAN;
#define CPL_HOLD    0x0022243CUL        /* wejscie: DWORD[8], dwie maski 128 impulsow RTC: dla RECV i dla SEND; w ustawionych wywolanie czeka. Same zera = wylaczone; actual = ile razy czekal */
#define CPL_DIRECT  0x00222444UL        /* tylko wersja pomiarowa (POMIAR): DWORD tryb 0 = bufor USBware, 1 = nasz bufor fizyczny; DWORD przesuniecie 0..3 */
#define DIRECT_LEN 4096UL
#define DIRECT_FILL 0xeeeeeeeeUL
#define CPL_MFI     0x00222440UL        /* wejscie: DWORD 0 = identyfikacja, wyjscie CPL_IO + certyfikat; DWORD 1 + 20 B = podpis, wyjscie CPL_IO + 128 B.
                                         * status: 0 dobrze, inaczej etap bledu MFI_*; actual = odczyty statusu ukladu */
enum {MFI_MODULE=1,MFI_ADDR,MFI_HASH,MFI_IDREAD,MFI_ID,MFI_LEN,MFI_CERT,MFI_DER,MFI_BUSY,MFI_WLEN,MFI_WDATA,MFI_START,MFI_TIMEOUT,MFI_CHIP,MFI_SIGLEN,MFI_SIGREAD};
typedef struct {DWORD tick,code,a,b,c;} CPL_EVENT;
typedef struct {
 DWORD magic,size,status,hash_bad,last_error,phase,registered,enabled;
 DWORD probes,claims,attaches,detaches,switches,switch_rc,switch_actual,switch_reply;
 DWORD node,usb,vid,pid,configs,config_index,config_value,config_len,setcfg_rc,mux_if;
 DWORD ncm_ctl[2],ncm_data[2],ncm_in[2],ncm_out[2],ncm_open[2],ncm_rc;
 DWORD ctl_state,ctl_rc,ctl_actual,guard,release_state,owner_ops,owner_name;
 DWORD ncm_int[2],mac_ok;BYTE mac[8];    /* mac: adres karty radia podany przez telefon (iMACAddress pierwszej pary) */
 CPL_CHAN ch[CPL_CHANNELS];
 DWORD events;CPL_EVENT ev[CPL_LOG];
} CPL_INFO;
/* Chwila: takty CPU (32 bity, tylko pomocniczo: licznik moze stawac w bezczynnosci), FRINDEX (mikroramki USB 125 us, 14 bitow), licznik RTC (1024 Hz). */
typedef struct {DWORD q,fr,rtc;} CPL_TIME;
typedef struct {DWORD what,q0,q1,value;} CPL_EDGE;   /* what 0 = FRINDEX, 1 = RTC; zmiana miedzy q0 a q1 */
#define CPL_EDGES 48
/* CPL_RECV: queued = zlecenie odczytu, done = wywolanie zwrotne po odebraniu danych */
typedef struct {DWORD magic,result,state,status,actual,seq;CPL_TIME queued,done;} CPL_IO;
/* CPL_IO.result */
#define IO_OK 0
#define IO_NOT_READY 1                  /* zla faza albo kanal zamkniety */
#define IO_PENDING 2                    /* jeszcze trwa */
#define IO_QUEUE 3                      /* USBware nie przyjal zadania */
#define IO_LOCK 4
#define IO_REFUSED 5
/* kody zdarzen: 1 uzbrojenie, 2 attach, 3 SET_CONFIGURATION, 4 0x52, 5 otwarcie kanalu, 6 detach, 7 EP0, 8 NCM, 9 oddanie, 10 blad transferu */
#endif
