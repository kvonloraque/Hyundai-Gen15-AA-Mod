/* USB103 launcher part: TLS handshake over the Android Auto control channel
 * (USB100 code; differences: head-unit files hu_cert.der + hu_key.der are
 * required, phone_ca.der / phone_name.txt optional for the verify-none
 * HyundaiTLS15.dll, and the loop returns right after AUTH_COMPLETE so that the
 * encrypted session (aa103.c) starts with the receive stream intact).
 * Included into HyundaiDiag103.c (uses its report helpers and capture unit).
 *
 * aasdk/openauto order after VERSION_RESPONSE (not MISMATCH): the head unit is
 * the TLS client; each TLS flight travels as message SSL_HANDSHAKE (0x0003),
 * plain, single frame on channel 0; after completion AUTH_COMPLETE (0x0004)
 * with payload 08 00. */
typedef struct {const BYTE*cert;DWORD cert_len;const BYTE*key;DWORD key_len;const BYTE*ca;DWORD ca_len;const char*peer_name;} TLS_CFG;
typedef DWORD (*TLS_OPEN)(const TLS_CFG*);
typedef DWORD (*TLS_FEED)(const BYTE*,DWORD);
typedef DWORD (*TLS_DRAIN)(BYTE*,DWORD);
typedef int (*TLS_STEP)(void);
typedef DWORD (*TLS_U)(void);
typedef int (*TLS_I)(void);
typedef int (*TLS_RW)(BYTE*,DWORD);
static TLS_FEED tls_feed;static TLS_DRAIN tls_drain;static TLS_RW tls_write,tls_read;
static void aa_session(void);
typedef struct {DWORD magic,result,state,status,actual,seq;} IO_HEAD;
#define TLS_WANT_READ (-0x6900)
#define TLS_WANT_WRITE (-0x6880)
static BYTE rxbuf[sizeof(IO_HEAD)+16384];
static BYTE stream[40000];static DWORD stream_len;
static BYTE msgbuf[40000];static DWORD msg_len,msg_total,msg_flags,msg_partial;
static BYTE tls_cap[16384];static DWORD tls_cap_len;
static BYTE cred[3][4096];
static BYTE frame[4200],drainbuf[4096],hs[16384];
static DWORD tls_dll,tls_selftest,tls_creds,tls_open,tls_first_step,tls_hello,tls_steps,tls_last_step,tls_done;
static DWORD tls_auth_sent,tls_peer_flags,tls_last_error,tls_rx_frames,tls_rx_msgs,tls_rx_tls_msgs,tls_rx_other;
static DWORD tls_tx_msgs,tls_rx_bytes,tls_polls,tls_detached,tls_fail,tls_after_auth_id,tls_after_auth_flags,tls_after_auth_len;
static DWORD tls_send_fail,tls_close;
static BYTE tls_after_auth[16];

static DWORD read_sibling(const WCHAR*name,BYTE*buf,DWORD max){
 WCHAR p[MAX_PATH];HANDLE h;DWORD n=0;
 sibling(p,name);h=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 if(h==INVALID_HANDLE_VALUE)return 0;
 if(!ReadFile(h,buf,max,&n,NULL)||n>=max)n=0;
 CloseHandle(h);return n;
}
/* v12 relay mode (PRZEKAZNIK.txt next to the EXE): all AA bytes go through HLNK (hlnk103.c). */
static DWORD hl_mode;
/* Cable mode (car mode, since a test version always when its library is there): Android Auto straight over the cable, no phone app, no change in the phone. The radio's USB
 * loses one byte now and then, always at L & ~3 of a transfer whose length L is not a multiple of 4 (tools/adb_link/README.md). With AES-CBC the
 * right value is found again by the complete check of the record (HyundaiTLSK.dll, HYTLS_Record; tools/aa_kabel/README.md); what we send always
 * has a length that is a multiple of 4. AES-CBC instead of GCM in this mode, with the complete HMAC check. */
static DWORD car_cable;
typedef int (*TLS_RECORD)(const BYTE*,DWORD,DWORD,BYTE*,DWORD);
typedef DWORD (*TLS_MENDED)(DWORD);
static TLS_RECORD tls_record;static TLS_MENDED tls_mended;
/* Places in the byte stream where a byte may be missing: the end of every transfer with such a length. */
#define HOLES 64
static DWORD hole_at[HOLES],hole_n,hole_lost;
static void hole_note(DWORD actual){
 if(!car_cable||!(actual&3))return;
 if(hole_n==HOLES){hole_lost++;memmove(hole_at,hole_at+1,(HOLES-1)*4);hole_n--;}
 hole_at[hole_n++]=stream_len-(actual&3);
}
static void hole_shift(DWORD n){DWORD i,k=0;for(i=0;i<hole_n;i++)if(hole_at[i]>=n)hole_at[k++]=hole_at[i]-n;hole_n=k;}
static DWORD hole_in(DWORD from,DWORD to){DWORD i;for(i=0;i<hole_n;i++)if(hole_at[i]>=from&&hole_at[i]<to)return hole_at[i];return 0xffffffffUL;}
/* The first plain record of a handshake flight cut into up to five: 5 bytes of header more each, until the transfer (6 bytes and the flight) is a
 * multiple of 4 and not of 512. The handshake itself does not change: its messages do not depend on how the records are cut. */
static DWORD tls_even(BYTE*d,DWORD n,DWORD cap){
 DWORD body,k,i,j;
 if(!car_cable||n<5||d[0]!=22)return n;
 body=((DWORD)d[3]<<8)|d[4];
 for(k=0;k<8;k++)if(!((n+5*k+6)&3)&&((n+5*k+6)&511))break;
 if(!k||k==8||body<=16*k||5+body>n||n+5*k>cap)return n;
 memmove(d+5*k+16*k,d+16*k,n-16*k);                                          /* what follows the short pieces, its header included */
 for(i=k;i-->0;){memmove(d+21*i+5,d+16*i+5,16);for(j=0;j<3;j++)d[21*i+j]=d[j];d[21*i+3]=0;d[21*i+4]=16;}
 i=21*k;for(j=0;j<3;j++)d[i+j]=d[j];body-=16*k;d[i+3]=(BYTE)(body>>8);d[i+4]=(BYTE)body;
 return n+5*k;
}
static BOOL hl_tx(const BYTE*p,DWORD n);
static DWORD hl_pump(void);
/* One AA message as a single plain frame on channel 0. */
static BOOL aa_send(DWORD id,const BYTE*p,DWORD n){
 IO_HEAD h;DWORD r,i,k;
 if(n+6>sizeof(frame)||n+2>0x3fff)return FALSE;
 frame[0]=0;frame[1]=3;frame[2]=(BYTE)((n+2)>>8);frame[3]=(BYTE)(n+2);frame[4]=(BYTE)(id>>8);frame[5]=(BYTE)id;
 for(i=0;i<n;i++)frame[6+i]=p[i];
 if(hl_mode){if(hl_tx(frame,n+6)){tls_tx_msgs++;return TRUE;}return FALSE;}
 for(k=0;k<60;k++){
  r=0;if(!DeviceIoControl(capture.dev,CAP_SEND,frame,n+6,&h,sizeof(h),&r,NULL)||r<sizeof(h))return FALSE;
  if(h.result==140){tls_tx_msgs++;return TRUE;}
  if(h.result!=166)return FALSE;   /* 166: previous OUT still in flight */
  Sleep(50);
 }
 return FALSE;
}
/* Pull one completed bulk IN transfer, if any, into the byte stream. */
static DWORD aa_poll(void){
 IO_HEAD*h=(IO_HEAD*)rxbuf;DWORD r=0,i;
 tls_polls++;
 if(hl_mode){r=hl_pump();if(r==168)tls_detached=1;return r;}
 if(!DeviceIoControl(capture.dev,CAP_RECV,NULL,0,rxbuf,sizeof(rxbuf),&r,NULL)||r<sizeof(IO_HEAD)||h->magic!=0x41434331UL)return 0xffffffffUL;
 if((h->result==140||h->result==168)&&!h->status&&h->actual&&r==sizeof(IO_HEAD)+h->actual&&stream_len+h->actual<=sizeof(stream)){
  for(i=0;i<h->actual;i++)stream[stream_len+i]=rxbuf[sizeof(IO_HEAD)+i];
  stream_len+=h->actual;tls_rx_bytes+=h->actual;hole_note(h->actual);
 }
 if(h->result==168)tls_detached=1;
 return h->result;
}
static void consume(DWORD n){DWORD i;for(i=n;i<stream_len;i++)stream[i-n]=stream[i];stream_len-=n;hole_shift(n);}
#include "hlnk103.c"
/* 1 when a complete channel-0 message is in msgbuf (FIRST/MIDDLE/LAST joined). */
static int aa_next(void){
 while(stream_len>=4){
  DWORD fl=stream[1],hdr=((fl&3)==1)?8:4,size=((DWORD)stream[2]<<8)|stream[3],i;
  if(stream_len<hdr||stream_len<hdr+size)return 0;
  tls_rx_frames++;
  if(stream[0]!=0){tls_rx_other++;consume(hdr+size);continue;}
  if((fl&3)==3||(fl&3)==1)msg_len=0;
  if(msg_len+size<=sizeof(msgbuf)){for(i=0;i<size;i++)msgbuf[msg_len+i]=stream[hdr+i];msg_len+=size;}
  msg_flags=fl;consume(hdr+size);
  if((fl&3)==3||(fl&3)==2){tls_rx_msgs++;return 1;}
 }
 return 0;
}
static void hexdump(const WCHAR*label,const BYTE*p,DWORD n){
 DWORD i,j;static const WCHAR d[]=L"0123456789ABCDEF";
 add(label);dec(n);add(L" bytes\r\n");
 for(i=0;i<n;i+=32){
  for(j=i;j<n&&j<i+32;j++){ch(d[p[j]>>4]);ch(d[p[j]&15]);}
  nl();if(((i/32)&15)==15)checkpoint();
 }
 checkpoint();
}
static DWORD be24(const BYTE*p){return ((DWORD)p[0]<<16)|((DWORD)p[1]<<8)|p[2];}
/* Records -> handshake stream -> message types; dump certificate list. */
static void tls_dissect(DWORD*server_hello,DWORD*certs){
 DWORD i=0,n=0,k,len,type;
 while(i+5<=tls_cap_len){
  len=((DWORD)tls_cap[i+3]<<8)|tls_cap[i+4];
  add(L"TLS record type ");dec(tls_cap[i]);add(L" version ");hex(((DWORD)tls_cap[i+1]<<8)|tls_cap[i+2]);add(L" length ");dec(len);nl();
  if(i+5+len>tls_cap_len){add(L"(record truncated in capture)\r\n");break;}
  if(tls_cap[i]==22)for(k=0;k<len&&n<sizeof(hs);k++)hs[n++]=tls_cap[i+5+k];
  if(tls_cap[i]==21&&len>=2){add(L"TLS alert level/description: ");dec(tls_cap[i+5]);add(L"/");dec(tls_cap[i+6]);nl();}
  i+=5+len;
 }
 checkpoint();
 for(i=0;i+4<=n;i+=4+len){
  type=hs[i];len=be24(hs+i+1);
  add(L"Handshake message type ");dec(type);add(L" length ");dec(len);nl();
  if(i+4+len>n){add(L"(message truncated)\r\n");break;}
  if(type==2){*server_hello=1;if(len>=38){add(L"Server version ");hex(((DWORD)hs[i+4]<<8)|hs[i+5]);nl();
    k=i+4+34+1+hs[i+4+34];if(k+2<=i+4+len){add(L"Cipher suite ");hex(((DWORD)hs[k]<<8)|hs[k+1]);nl();}}}
  if(type==11&&len>=3){
   DWORD p=i+7,end=i+4+len,c=0,cl;
   while(p+3<=end){cl=be24(hs+p);if(p+3+cl>end)break;add(L"Phone certificate ");dec(c);nl();hexdump(L"Certificate DER ",hs+p+3,cl);p+=3+cl;c++;}
   *certs=c;
  }
  if(type==13)add(L"Phone requests a client certificate\r\n");
 }
 checkpoint();
}
static DWORD tls_verdict_code;
static void tls_stage(void){
 WCHAR p[MAX_PATH];HMODULE dll;TLS_CFG cfg;char peer[64];DWORD n,i,t0,t_hello=0,t_auth=0,server_hello=0,certs=0,id;int rc;
 TLS_OPEN Open;TLS_FEED Feed;TLS_DRAIN Drain;TLS_STEP Step;TLS_U Done,PeerFlags,Close,SelfTest;TLS_I LastError;
 add(L"\r\n=== TLS STAGE ===\r\n");checkpoint();
 sibling(p,car_cable?L"HyundaiTLSK.dll":L"HyundaiTLS15.dll");dll=LoadLibraryW(p);tls_dll=dll!=NULL;field(L"TLS DLL loaded: ",tls_dll);
 if(!dll){checkpoint();return;}
 Open=(TLS_OPEN)GetProcAddressW(dll,L"HYTLS_Open");Feed=(TLS_FEED)GetProcAddressW(dll,L"HYTLS_Feed");
 Drain=(TLS_DRAIN)GetProcAddressW(dll,L"HYTLS_Drain");Step=(TLS_STEP)GetProcAddressW(dll,L"HYTLS_Step");
 Done=(TLS_U)GetProcAddressW(dll,L"HYTLS_HandshakeDone");PeerFlags=(TLS_U)GetProcAddressW(dll,L"HYTLS_PeerFlags");
 LastError=(TLS_I)GetProcAddressW(dll,L"HYTLS_LastError");Close=(TLS_U)GetProcAddressW(dll,L"HYTLS_Close");
 SelfTest=(TLS_U)GetProcAddressW(dll,L"HYTLS_SelfTest");
 tls_write=(TLS_RW)GetProcAddressW(dll,L"HYTLS_Write");tls_read=(TLS_RW)GetProcAddressW(dll,L"HYTLS_Read");tls_feed=Feed;tls_drain=Drain;
 tls_record=car_cable?(TLS_RECORD)GetProcAddressW(dll,L"HYTLS_Record"):NULL;tls_mended=car_cable?(TLS_MENDED)GetProcAddressW(dll,L"HYTLS_Mended"):NULL;
 if(car_cable&&(!tls_record||!tls_mended)){add(L"TLS export missing (cable mode)\r\n");checkpoint();return;}
 if(!Open||!Feed||!Drain||!Step||!Done||!PeerFlags||!LastError||!Close||!SelfTest||!tls_write||!tls_read){add(L"TLS export missing\r\n");checkpoint();return;}
 tls_selftest=SelfTest();field(L"TLS self-test: ",tls_selftest);
 /* Head-unit files placed by the user next to the EXE (checked before the
  * session starts). The verify-none TLS layer needs no phone CA or name;
  * phone_ca.der and phone_name.txt are passed only when present. */
 cfg.cert_len=read_sibling(L"hu_cert.der",cred[0],sizeof(cred[0]));cfg.key_len=read_sibling(L"hu_key.der",cred[1],sizeof(cred[1]));
 cfg.ca_len=read_sibling(L"phone_ca.der",cred[2],sizeof(cred[2]));
 tls_creds=cfg.cert_len&&cfg.key_len?1:0;
 cfg.cert=cred[0];cfg.key=cred[1];cfg.ca=cfg.ca_len?cred[2]:NULL;
 n=read_sibling(L"phone_name.txt",(BYTE*)peer,sizeof(peer));while(n&&(peer[n-1]=='\r'||peer[n-1]=='\n'||peer[n-1]==' '))n--;
 peer[n]=0;cfg.peer_name=n?peer:NULL;
 field(L"Credentials (1=hu_cert.der + hu_key.der): ",tls_creds);field(L"Certificate bytes: ",cfg.cert_len);field(L"Key bytes: ",cfg.key_len);field(L"CA bytes (optional): ",cfg.ca_len);field(L"Peer name given (optional): ",n!=0);
 if(!tls_creds){add(L"Credential files missing\r\n");checkpoint();return;}
 tls_open=Open(&cfg);field(L"TLS open: ",tls_open);
 if(!tls_open){hf(L"TLS last error: ",(DWORD)LastError());checkpoint();return;}
 rc=Step();tls_first_step=(DWORD)rc;hf(L"First step: ",tls_first_step);
 n=Drain(drainbuf,sizeof(drainbuf));field(L"ClientHello bytes: ",n);n=tls_even(drainbuf,n,sizeof(drainbuf));
 tls_hello=n&&aa_send(3,drainbuf,n);field(L"ClientHello sent: ",tls_hello);checkpoint();
 t0=GetTickCount();
 while(tls_hello&&(DWORD)(GetTickCount()-t0)<25000){
  if(aa_poll()==168)tls_detached=1;
  while(aa_next()){
   id=msg_len>=2?(((DWORD)msgbuf[0]<<8)|msgbuf[1]):0;
   if(msg_flags&8){tls_rx_other++;if(tls_auth_sent&&!tls_after_auth_len){tls_after_auth_flags=msg_flags;tls_after_auth_len=msg_len;for(i=0;i<16&&i<msg_len;i++)tls_after_auth[i]=msgbuf[i];}continue;}
   if(tls_auth_sent&&!tls_after_auth_len){tls_after_auth_id=id;tls_after_auth_flags=msg_flags;tls_after_auth_len=msg_len;for(i=0;i<16&&i<msg_len;i++)tls_after_auth[i]=msgbuf[i];}
   if(id!=3||tls_done)continue;
   if(!tls_rx_tls_msgs++)t_hello=GetTickCount();
   for(i=2;i<msg_len&&tls_cap_len<sizeof(tls_cap);i++)tls_cap[tls_cap_len++]=msgbuf[i];
   Feed(msgbuf+2,msg_len-2);
   rc=Step();tls_steps++;tls_last_step=(DWORD)rc;
   n=Drain(drainbuf,sizeof(drainbuf));n=tls_even(drainbuf,n,sizeof(drainbuf));
   if(n&&!aa_send(3,drainbuf,n))tls_send_fail=1;
   if(Done()){tls_done=1;if(aa_send(4,(const BYTE*)"\x08\x00",2)){tls_auth_sent=1;t_auth=GetTickCount();}if(car_cable){tls_time(tls_cap,tls_cap_len,t_hello);hl_clock();}break;}
   else if(rc<0&&rc!=TLS_WANT_READ&&rc!=TLS_WANT_WRITE)tls_fail=1;
  }
  /* AUTH_COMPLETE sent: the session (aa103.c) takes over the stream as is. */
  if(tls_fail||tls_send_fail||tls_detached||tls_done)break;
  Sleep(20);
 }
 (void)t_auth;
 if(tls_auth_sent)aa_session();
 if(hl_mode){if(!tls_auth_sent)hl_report();hl_close();if(!car_mode||car_ending)hl_send_report();}
 tls_peer_flags=PeerFlags();tls_last_error=(DWORD)LastError();tls_close=Close();
 field(L"Handshake steps: ",tls_steps);hf(L"Last step: ",tls_last_step);field(L"Handshake done: ",tls_done);
 hf(L"Peer verify flags: ",tls_peer_flags);hf(L"TLS last error: ",tls_last_error);field(L"TLS close: ",tls_close);
 field(L"AA frames received: ",tls_rx_frames);field(L"AA messages received: ",tls_rx_msgs);field(L"SSL_HANDSHAKE received: ",tls_rx_tls_msgs);
 field(L"Other/encrypted messages: ",tls_rx_other);field(L"Messages sent: ",tls_tx_msgs);field(L"Bytes received: ",tls_rx_bytes);
 field(L"Receive polls: ",tls_polls);field(L"Detached during TLS: ",tls_detached);field(L"Send failure: ",tls_send_fail);
 field(L"AUTH_COMPLETE sent: ",tls_auth_sent);
 if(tls_after_auth_len){hf(L"Next message id: ",tls_after_auth_id);hf(L"Next message flags: ",tls_after_auth_flags);
  field(L"Next message length: ",tls_after_auth_len);byteshex(L"Next message head: ",tls_after_auth,tls_after_auth_len<16?tls_after_auth_len:16);}
 checkpoint();
 hexdump(L"Phone TLS bytes ",tls_cap,tls_cap_len);
 tls_dissect(&server_hello,&certs);
 field(L"Phone certificates captured: ",certs);
 tls_verdict_code=tls_auth_sent?4:tls_done?3:certs?2:server_hello?1:0;
 checkpoint();
}
