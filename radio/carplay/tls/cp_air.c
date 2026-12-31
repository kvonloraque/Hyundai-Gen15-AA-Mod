/* Serwer AirPlay dla CarPlay po kablu: IPv6/TCP/UDP na ramkach Ethernet z NCM, parowanie, sesja, obraz.
 * Bez wejscia/wyjscia: program podaje ramki (AirRx), zabiera ramki do wyslania (AirTx), obraz (AirVideo) i dziennik (AirLog).
 * Protokol wedlug opisow projektu headunit-toolkit (MIT, (c) 2026 Open Head Unit Toolkit contributors), docs/carplay-session.md i carplay-pairing.md.
 * Kod wlasny. Sumy TCP i UDP sa sprawdzane przy KAZDYM odbiorze: radio gubi bajty w transferach BULK (NOTATKI.md), a TCP je wtedy ponawia.
 * Dziennik nie zawiera nazw, adresow, identyfikatorow ani kluczy. */
#include "mbedtls/bignum.h"
#include "mbedtls/chachapoly.h"
#include "mbedtls/hkdf.h"
#include "mbedtls/md.h"
#include "mbedtls/sha1.h"
#include "mbedtls/sha512.h"
#include "mbedtls/aes.h"
#include <string.h>
#include "cp_ed.h"
typedef unsigned int T32;typedef unsigned char T8;typedef unsigned long long T64;
extern int CPT_Random(T8*,T32);
#ifdef HY_TLS_HOST
extern unsigned int HYHOST_Tick(void);
#define TICK HYHOST_Tick
#else
extern unsigned int GetTickCount(void);
#define TICK GetTickCount
#endif
#define MIN(a,b) ((a)<(b)?(a):(b))
#define VERSION "320.14"
#define DISPLAY "48593237-0000-4000-8000-000000000110"
#define WIDTH 800
#define HEIGHT 480
#define P_CTRL 7000
#define P_EVT 7001
#define P_SCR 7002
#define P_TIME 7010
#define P_KEEP 7011
#define P_AUD 7020
/* Adres karty radia; CPT_AirMac podmienia go na podany przez telefon. Z niego adres IPv6 (EUI-64) i identyfikator urzadzenia. */
static char DEVID[18]="02:48:59:32:37:01";
static T8 MAC[6]={0x02,0x48,0x59,0x32,0x37,0x01},US[16]={0xfe,0x80,0,0,0,0,0,0,0x00,0x48,0x59,0xff,0xfe,0x32,0x37,0x01};
enum {S_PEER,S_PONG,S_SYN,S_PAIRED,S_VERIFIED,S_AUTH,S_SETUP,S_INFO,S_RECORD,S_EVENT,S_SCREEN,S_CONFIG,S_FRAMES,S_BADFRAMES,S_IDR,S_BYTES,S_BADSUM,S_OOO,S_RETX,S_CTRL,S_PROFILE,S_LEVEL,S_FEEDBACK,S_TOUCH,S_DROPAU,S_RXTCP,S_AUDIO,S_NEEDKEY,S_RESYNC,S_TEARDOWN,S_DELAY,S_APKT,S_ABAD,S_ALOST,S_UI,S_MIC,S_FIXED,S_COUNT};
static T32 st[S_COUNT];

/* ---- dziennik ---- */
static char lg[16384];static T32 lgn;static char lb[400];static T32 lbn;
static void ls(const char*x){while(*x&&lbn<sizeof(lb)-1)lb[lbn++]=*x++;}
static void lu(T64 v){char t[24];int n=0;do{T64 q=v/10;t[n++]=(char)('0'+(int)(v-q*10));v=q;}while(v);while(n&&lbn<sizeof(lb)-1)lb[lbn++]=t[--n];}
static void lx(const T8*p,T32 n){static const char h[]="0123456789abcdef";while(n--&&lbn<sizeof(lb)-2){lb[lbn++]=h[*p>>4];lb[lbn++]=h[*p++&15];}}
static void le(void){T32 i;if(lgn+lbn+1<=sizeof(lg)){for(i=0;i<lbn;i++)lg[lgn++]=lb[i];lg[lgn++]='\n';}lbn=0;}
static void lt(const char*x){ls(x);le();}
int CPT_AirLog(T8*o,T32 cap){T32 i=0,k;if(!lgn)return 0;while(i<lgn&&lg[i]!='\n')i++;k=MIN(i,cap);memcpy(o,lg,k);i++;memmove(lg,lg+i,lgn-i);lgn-=i;return k?(int)k:1;}

/* ---- kryptografia ---- */
static void ctrn(T8*n,T32 c){memset(n,0,12);n[4]=(T8)c;n[5]=(T8)(c>>8);n[6]=(T8)(c>>16);n[7]=(T8)(c>>24);}
static void label(T8*n,const char*x){memset(n,0,4);memcpy(n+4,x,8);}
/* o moze byc tym samym buforem co d */
static void seal(const T8*k,const T8*n,const T8*aad,T32 an,const T8*d,T32 dn,T8*o){mbedtls_chachapoly_context c;mbedtls_chachapoly_init(&c);mbedtls_chachapoly_setkey(&c,k);mbedtls_chachapoly_encrypt_and_tag(&c,dn,n,aad,an,d,o,o+dn);mbedtls_chachapoly_free(&c);}
static int unseal(const T8*k,const T8*n,const T8*aad,T32 an,const T8*d,T32 dn,T8*o){int r;mbedtls_chachapoly_context c;if(dn<16)return -1;mbedtls_chachapoly_init(&c);mbedtls_chachapoly_setkey(&c,k);r=mbedtls_chachapoly_auth_decrypt(&c,dn-16,n,aad,an,d+dn-16,d,o);mbedtls_chachapoly_free(&c);return r;}
static T8 secret[64];static T32 secn;                     /* wspolny sekret sesji: z pair-verify albo (transient) z SRP */
static void kdf(T8*o,const T8*ikm,T32 n,const char*salt,const char*info){mbedtls_hkdf(mbedtls_md_info_from_type(MBEDTLS_MD_SHA512),(const T8*)salt,strlen(salt),ikm,n,(const T8*)info,strlen(info),o,32);}

/* ---- tozsamosc radia i telefonu ---- */
static T8 seed[32],pk[32],cid[64],cpk[32];static T32 cidn;static char pkhex[65];static T32 inited;
/* SRP-6a, grupa 3072 bity (RFC 5054), SHA-512, kod 3939. v i B licza sie z gory, bo telefon nie czeka dlugo. */
static const T8 N3072[384]={
0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xC9,0x0F,0xDA,0xA2,0x21,0x68,0xC2,0x34,0xC4,0xC6,0x62,0x8B,0x80,0xDC,0x1C,0xD1,0x29,0x02,0x4E,0x08,0x8A,0x67,0xCC,0x74,
0x02,0x0B,0xBE,0xA6,0x3B,0x13,0x9B,0x22,0x51,0x4A,0x08,0x79,0x8E,0x34,0x04,0xDD,0xEF,0x95,0x19,0xB3,0xCD,0x3A,0x43,0x1B,0x30,0x2B,0x0A,0x6D,0xF2,0x5F,0x14,0x37,
0x4F,0xE1,0x35,0x6D,0x6D,0x51,0xC2,0x45,0xE4,0x85,0xB5,0x76,0x62,0x5E,0x7E,0xC6,0xF4,0x4C,0x42,0xE9,0xA6,0x37,0xED,0x6B,0x0B,0xFF,0x5C,0xB6,0xF4,0x06,0xB7,0xED,
0xEE,0x38,0x6B,0xFB,0x5A,0x89,0x9F,0xA5,0xAE,0x9F,0x24,0x11,0x7C,0x4B,0x1F,0xE6,0x49,0x28,0x66,0x51,0xEC,0xE4,0x5B,0x3D,0xC2,0x00,0x7C,0xB8,0xA1,0x63,0xBF,0x05,
0x98,0xDA,0x48,0x36,0x1C,0x55,0xD3,0x9A,0x69,0x16,0x3F,0xA8,0xFD,0x24,0xCF,0x5F,0x83,0x65,0x5D,0x23,0xDC,0xA3,0xAD,0x96,0x1C,0x62,0xF3,0x56,0x20,0x85,0x52,0xBB,
0x9E,0xD5,0x29,0x07,0x70,0x96,0x96,0x6D,0x67,0x0C,0x35,0x4E,0x4A,0xBC,0x98,0x04,0xF1,0x74,0x6C,0x08,0xCA,0x18,0x21,0x7C,0x32,0x90,0x5E,0x46,0x2E,0x36,0xCE,0x3B,
0xE3,0x9E,0x77,0x2C,0x18,0x0E,0x86,0x03,0x9B,0x27,0x83,0xA2,0xEC,0x07,0xA2,0x8F,0xB5,0xC5,0x5D,0xF0,0x6F,0x4C,0x52,0xC9,0xDE,0x2B,0xCB,0xF6,0x95,0x58,0x17,0x18,
0x39,0x95,0x49,0x7C,0xEA,0x95,0x6A,0xE5,0x15,0xD2,0x26,0x18,0x98,0xFA,0x05,0x10,0x15,0x72,0x8E,0x5A,0x8A,0xAA,0xC4,0x2D,0xAD,0x33,0x17,0x0D,0x04,0x50,0x7A,0x33,
0xA8,0x55,0x21,0xAB,0xDF,0x1C,0xBA,0x64,0xEC,0xFB,0x85,0x04,0x58,0xDB,0xEF,0x0A,0x8A,0xEA,0x71,0x57,0x5D,0x06,0x0C,0x7D,0xB3,0x97,0x0F,0x85,0xA6,0xE1,0xE4,0xC7,
0xAB,0xF5,0xAE,0x8C,0xDB,0x09,0x33,0xD7,0x1E,0x8C,0x94,0xE0,0x4A,0x25,0x61,0x9D,0xCE,0xE3,0xD2,0x26,0x1A,0xD2,0xEE,0x6B,0xF1,0x2F,0xFA,0x06,0xD9,0x8A,0x08,0x64,
0xD8,0x76,0x02,0x73,0x3E,0xC8,0x6A,0x64,0x52,0x1F,0x2B,0x18,0x17,0x7B,0x20,0x0C,0xBB,0xE1,0x17,0x57,0x7A,0x61,0x5D,0x6C,0x77,0x09,0x88,0xC0,0xBA,0xD9,0x46,0xE2,
0x08,0xE2,0x4F,0xA0,0x74,0xE5,0xAB,0x31,0x43,0xDB,0x5B,0xFC,0xE0,0xFD,0x10,0x8E,0x4B,0x82,0xD1,0x20,0xA9,0x3A,0xD2,0xCA,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
static T8 salt[16],pB[384],K[64];static mbedtls_mpi mN,mv,mb,RR;static T32 srpok;
#define TRY(x) do{if((r=(x))!=0)goto end;}while(0)
static int srp_init(void){
 int r;T8 h[64],g[384];mbedtls_mpi x,k,t,G;static const char ip[]="Pair-Setup:3939";
 mbedtls_mpi_init(&x);mbedtls_mpi_init(&k);mbedtls_mpi_init(&t);mbedtls_mpi_init(&G);mbedtls_mpi_init(&mN);mbedtls_mpi_init(&mv);mbedtls_mpi_init(&mb);mbedtls_mpi_init(&RR);
 TRY(CPT_Random(salt,16));TRY(CPT_Random(h,32));TRY(mbedtls_mpi_read_binary(&mb,h,32));TRY(mbedtls_mpi_read_binary(&mN,N3072,384));TRY(mbedtls_mpi_lset(&G,5));
 cp_sha512(h,ip,15,0,0,0,0);cp_sha512(h,salt,16,h,64,0,0);TRY(mbedtls_mpi_read_binary(&x,h,64));TRY(mbedtls_mpi_exp_mod(&mv,&G,&x,&mN,&RR));
 memset(g,0,384);g[383]=5;cp_sha512(h,N3072,384,g,384,0,0);TRY(mbedtls_mpi_read_binary(&k,h,64));
 TRY(mbedtls_mpi_exp_mod(&t,&G,&mb,&mN,&RR));TRY(mbedtls_mpi_mul_mpi(&k,&k,&mv));TRY(mbedtls_mpi_add_mpi(&k,&k,&t));TRY(mbedtls_mpi_mod_mpi(&k,&k,&mN));TRY(mbedtls_mpi_write_binary(&k,pB,384));srpok=1;
end:mbedtls_mpi_free(&x);mbedtls_mpi_free(&k);mbedtls_mpi_free(&t);mbedtls_mpi_free(&G);return r;
}
/* Sprawdza dowod telefonu; 0 = dobry, dowod radia w m2. */
static int srp_proof(const T8*A,T32 an,const T8*M,T8*m2){
 int r;T8 pA[384],h[64],hi[64],five=5,b[384];T32 i,n;mbedtls_mpi a,u,t;mbedtls_sha512_context c;
 if(!srpok||!an||an>384)return -1;
 memset(pA,0,384);memcpy(pA+384-an,A,an);mbedtls_mpi_init(&a);mbedtls_mpi_init(&u);mbedtls_mpi_init(&t);
 TRY(mbedtls_mpi_read_binary(&a,pA,384));TRY(mbedtls_mpi_mod_mpi(&a,&a,&mN));if(!mbedtls_mpi_cmp_int(&a,0)){r=-1;goto end;}
 cp_sha512(h,pA,384,pB,384,0,0);TRY(mbedtls_mpi_read_binary(&u,h,64));TRY(mbedtls_mpi_exp_mod(&t,&mv,&u,&mN,&RR));
 TRY(mbedtls_mpi_mul_mpi(&t,&t,&a));TRY(mbedtls_mpi_mod_mpi(&t,&t,&mN));TRY(mbedtls_mpi_exp_mod(&t,&t,&mb,&mN,&RR));
 n=(T32)mbedtls_mpi_size(&t);TRY(mbedtls_mpi_write_binary(&t,b,n));cp_sha512(K,b,n,0,0,0,0);                /* S bez zer wiodacych */
 cp_sha512(h,N3072,384,0,0,0,0);cp_sha512(hi,&five,1,0,0,0,0);for(i=0;i<64;i++)h[i]^=hi[i];
 cp_sha512(hi,"Pair-Setup",10,0,0,0,0);
 mbedtls_sha512_init(&c);mbedtls_sha512_starts(&c,0);mbedtls_sha512_update(&c,h,64);mbedtls_sha512_update(&c,hi,64);mbedtls_sha512_update(&c,salt,16);mbedtls_sha512_update(&c,pA,384);
 mbedtls_sha512_update(&c,pB,384);mbedtls_sha512_update(&c,K,64);mbedtls_sha512_finish(&c,h);mbedtls_sha512_free(&c);
 for(i=0,n=0;i<64;i++)n|=h[i]^M[i];
 if(n){r=-1;goto end;}
 cp_sha512(m2,pA,384,h,64,K,64);
end:mbedtls_mpi_free(&a);mbedtls_mpi_free(&u);mbedtls_mpi_free(&t);return r;
}

/* ---- polaczenia ---- */
#define TXQ 32768
#define RQ 24576
#define NC 3
typedef struct {T32 a,b;} SPAN;
typedef struct {
 T32 port,up,pport,rcv,una,nxt,iss,pwnd,ack,dup,synack,last,tries,no,txn,enc,rc,wc,en,rn,hold,rw,edge;
 T8 mac[6],ip[16],kr[32],kw[32],*rb;SPAN o[8];
 T8 tx[TXQ],eb[16384+18],rq[RQ];
} CONN;
static T8 rb0[16384],rb1[16384],rb2[65536];
static CONN cn[NC];static T32 now_;
#define CTRL (&cn[0])
#define EVT (&cn[1])
#define SCR (&cn[2])
static T8 pmac[6],pip[16];
#define SBUF 700000
static T8 sb[SBUF];static T32 sbn,skeyed,sctr,annexed;static T8 skey[32];static T8 cfg[1024];static T32 cfgn,wantidr;
static T32 g16(const T8*p){return (T32)p[0]<<8|p[1];}
static T32 g32(const T8*p){return (T32)p[0]<<24|(T32)p[1]<<16|(T32)p[2]<<8|p[3];}
static void w16(T8*p,T32 v){p[0]=(T8)(v>>8);p[1]=(T8)v;}
static void w32(T8*p,T32 v){w16(p,v>>16);w16(p+2,v);}
static T32 sum(const T8*ip,const T8*p,T32 n,T32 next){T32 s=n+next,i;for(i=8;i<40;i+=2)s+=g16(ip+i);for(i=0;i+1<n;i+=2)s+=g16(p+i);if(n&1)s+=(T32)p[n-1]<<8;while(s>>16)s=(s&0xffff)+(s>>16);return s;}
/* Naglowki; tresc warstwy 4 juz lezy od o+54. cs = polozenie sumy. */
static T32 l3(T8*o,const T8*mac,const T8*dst,T32 next,T32 n,T32 cs){T32 x;
 memcpy(o,mac,6);memcpy(o+6,MAC,6);o[12]=0x86;o[13]=0xdd;o[14]=0x60;o[15]=o[16]=o[17]=0;w16(o+18,n);o[20]=(T8)next;o[21]=255;memcpy(o+22,US,16);memcpy(o+38,dst,16);
 w16(o+54+cs,0);x=~sum(o+14,o+54,n,next)&0xffff;w16(o+54+cs,x||next!=17?x:0xffff);return 54+n;}
static T8 pq[8][1514];static T32 pql[8],pqh,pqn;
static T8*pnew(void){return pqn<8?pq[(pqh+pqn)%8]:0;}
static void pput(T32 n){pql[(pqh+pqn)%8]=n;pqn++;}
/* Spowalnianie telefonu: gdy dekoder ma zaleglosc, okno TCP obrazu przestaje sie przesuwac (nigdy sie nie cofa). */
static T32 paused,paused_small,fps;
static T32 window(CONN*c){T32 w=MIN(c->rw,65535);if(c!=&cn[2]){return w;}if(paused){w=c->edge-c->rcv;if((int)w<0)w=0;}else{if(paused_small)w=12288;if((int)(c->edge-c->rcv)>(int)w)w=c->edge-c->rcv;c->edge=c->rcv+w;}return w;}
static T32 seg(CONN*c,T8*o,T32 flags,T32 seq,const T8*d,T32 n){
 T8*p=o+54;T32 h=flags&2?24:20;memset(p,0,h);w16(p,c->port);w16(p+2,c->pport);w32(p+4,seq);w32(p+8,c->rcv);p[12]=(T8)(h<<2);p[13]=(T8)flags;w16(p+14,window(c));
 if(h==24){p[20]=2;p[21]=4;w16(p+22,1400);}
 if(n)memcpy(p+h,d,n);
 c->ack=0;return l3(o,c->mac,c->ip,6,h+n,16);
}
/* Nastepna ramka do wyslania; 0 = nic. */
int CPT_AirTx(T8*o,T32 cap){
 T32 i,n,off;if(cap<1514)return 0;
 if(pqn){n=pql[pqh];memcpy(o,pq[pqh],n);pqh=(pqh+1)%8;pqn--;return (int)n;}
 for(i=0;i<NC;i++){CONN*c=&cn[i];if(!c->up)continue;
  if(c->synack){c->synack=0;return (int)seg(c,o,0x12,c->iss,0,0);}
  if(c->up==3){if(c->ack)return (int)seg(c,o,0x11,c->nxt,0,0);continue;}
  off=c->nxt-c->una;
  if(off<c->txn&&off<c->pwnd){n=MIN(MIN(c->txn-off,c->pwnd-off),1400);if(!off){c->last=now_;}c->nxt+=n;return (int)seg(c,o,off+n==c->txn?0x18:0x10,c->nxt-n,c->tx+off,n);}
  if(c->dup){c->dup--;return (int)seg(c,o,0x10,c->nxt,0,0);}
  if(c->ack)return (int)seg(c,o,0x10,c->nxt,0,0);
 }
 return 0;
}
static void drop(CONN*c,const char*why){if(!c->up)return;ls(c==CTRL?"polaczenie sterujace: ":c==EVT?"kanal zdarzen: ":"kanal obrazu: ");lt(why);c->up=0;if(c==CTRL)st[S_CTRL]=0;}
int CPT_AirTick(T32 now){T32 i;now_=now;for(i=0;i<NC;i++){CONN*c=&cn[i];if(c->up==2&&c->txn&&now-c->last>300){if(++c->tries>20){drop(c,"brak potwierdzen");continue;}c->nxt=c->una;c->last=now;st[S_RETX]++;}}return 0;}
static void say(CONN*c,const T8*d,T32 n){
 if(c->up!=2)return;
 if(!c->enc){if(c->txn+n>TXQ){drop(c,"pelna kolejka");return;}memcpy(c->tx+c->txn,d,n);c->txn+=n;return;}
 while(n){T32 k=MIN(n,16384);T8 nn[12],*o=c->tx+c->txn;if(c->txn+k+18>TXQ){drop(c,"pelna kolejka");return;}
  o[0]=(T8)k;o[1]=(T8)(k>>8);ctrn(nn,c->wc++);seal(c->kw,nn,o,2,d,k,o+2);c->txn+=k+18;d+=k;n-=k;}
}
static void crypt_on(CONN*c,const char*s,const char*rd,const char*wr){kdf(c->kr,secret,secn,s,rd);kdf(c->kw,secret,secn,s,wr);c->rc=c->wc=c->en=0;c->enc=1;}

/* ---- plist binarny ---- */
typedef struct {T8 t;short next,child,last;T32 n,hi;const void*p;} ND;            /* t: 0 bool 1 int 2 tekst 3 dane 4 tablica 5 slownik */
static ND nd[420];static T32 ndn;
static int node(int t,T32 n,T32 hi,const void*p){ND*x;if(ndn==420)return 0;x=&nd[ndn];x->t=(T8)t;x->next=x->child=x->last=-1;x->n=n;x->hi=hi;x->p=p;return (int)ndn++;}
static int nb(int v){return node(0,(T32)v,0,0);}
static int ni(int v){return node(1,(T32)v,v<0?0xffffffffU:0,0);}
static int ns(const char*x){return node(2,(T32)strlen(x),0,x);}
static int na(int a,int v){if(nd[a].last<0)nd[a].child=(short)v;else nd[nd[a].last].next=(short)v;nd[a].last=(short)v;nd[a].n++;return v;}
static int kv(int d,const char*k,int v){na(d,ns(k));return na(d,v);}
static int arr(void){return node(4,0,0,0);}
static int dic(void){return node(5,0,0,0);}
static T32 bp_write(T8*o,T32 cap){
 static T32 off[420];T32 n=8,i,k;int c;memcpy(o,"bplist00",8);
 for(i=0;i<ndn;i++){ND*x=&nd[i];T32 cnt=x->t==5?x->n/2:x->n,mark=x->t==2?0x50:x->t==3?0x40:x->t==4?0xa0:0xd0;
  off[i]=n;if(n+(x->t<2?0:x->n*(x->t<4?1:2))+24>cap)return 0;
  if(!x->t){o[n++]=x->n?9:8;continue;}
  if(x->t==1){if(x->hi==0xffffffffU||(x->hi&&x->hi<0x80000000U)){o[n++]=0x13;w32(o+n,x->hi);w32(o+n+4,x->n);n+=8;}
   else if(x->hi){o[n++]=0x14;w32(o+n,0);w32(o+n+4,0);w32(o+n+8,x->hi);w32(o+n+12,x->n);n+=16;}
   else if(x->n>=0x80000000U){o[n++]=0x13;w32(o+n,0);w32(o+n+4,x->n);n+=8;}
   else if(x->n>65535){o[n++]=0x12;w32(o+n,x->n);n+=4;}else if(x->n>255){o[n++]=0x11;w16(o+n,x->n);n+=2;}else{o[n++]=0x10;o[n++]=(T8)x->n;}continue;}
  if(cnt<15)o[n++]=(T8)(mark|cnt);else{o[n++]=(T8)(mark|15);o[n++]=0x11;w16(o+n,cnt);n+=2;}
  if(x->t<4){memcpy(o+n,x->p,x->n);n+=x->n;}
  else if(x->t==4)for(c=x->child;c>=0;c=nd[c].next){w16(o+n,(T32)c);n+=2;}
  else{for(k=0,c=x->child;c>=0;c=nd[c].next,k++)if(!(k&1)){w16(o+n,(T32)c);n+=2;}
   for(k=0,c=x->child;c>=0;c=nd[c].next,k++)if(k&1){w16(o+n,(T32)c);n+=2;}}
 }
 k=n;if(n+2*ndn+32>cap)return 0;
 for(i=0;i<ndn;i++){w16(o+n,off[i]);n+=2;}
 memset(o+n,0,32);o[n+6]=2;o[n+7]=2;w32(o+n+12,ndn);w32(o+n+28,k);return n+32;
}
/* Odczyt: obiekt = numer; -1 = brak. Wszystkie granice sprawdzane. */
static struct {const T8*b;T32 n,os,rs,num,top,tab;} pl;
static T32 be(const T8*p,T32 k){T32 v=0;while(k--)v=v<<8|*p++;return v;}
static int bp_open(const T8*b,T32 n){const T8*t=b+n-32;pl.b=b;pl.n=n;if(n<40||memcmp(b,"bplist00",8))return -1;
 pl.os=t[6];pl.rs=t[7];pl.num=g32(t+12);pl.top=g32(t+20);pl.tab=g32(t+28);
 if(!pl.os||pl.os>4||!pl.rs||pl.rs>4||!pl.num||pl.num>4096||pl.tab>=n||pl.num*pl.os>n-32-pl.tab||pl.top>=pl.num)return -1;return (int)pl.top;}
/* Typ (gorne 4 bity), liczba elementow, dane. */
static int bp_obj(int i,T32*cnt,const T8**d){T32 o,m,k;if(i<0||(T32)i>=pl.num)return -1;o=be(pl.b+pl.tab+(T32)i*pl.os,pl.os);if(o>=pl.tab)return -1;
 m=pl.b[o++];k=m&15;m>>=4;if(m==1||m==2){k=1U<<k;if(k>16)return -1;}else if(m!=0&&k==15&&m!=8){T32 z;if(o>=pl.tab||(pl.b[o]>>4)!=1)return -1;z=1U<<(pl.b[o++]&15);if(z>4||o+z>pl.tab)return -1;k=be(pl.b+o,z);o+=z;}
 if(k>pl.n)return -1;
 *cnt=k;*d=pl.b+o;if(m>1){T32 z=m==6?2*k:m==10?k*pl.rs:m==13?2*k*pl.rs:k;if(z>pl.tab-o)return -1;}else if(m==1&&k>pl.tab-o)return -1;
 return (int)m;}
static int ref(const T8*d,T32 i){return (int)be(d+i*pl.rs,pl.rs);}
static int bp_is(int i,const char*x){T32 n;const T8*d;return bp_obj(i,&n,&d)==5&&n==strlen(x)&&!memcmp(d,x,n);}
static int bp_get(int o,const char*k){T32 n,i;const T8*d;if(bp_obj(o,&n,&d)!=13)return -1;for(i=0;i<n;i++)if(bp_is(ref(d,i),k))return ref(d,n+i);return -1;}
static int bp_int(int o,T32*lo,T32*hi){T32 n;const T8*d;*lo=*hi=0;if(bp_obj(o,&n,&d)!=1)return -1;if(n>=8){*lo=g32(d+n-4);*hi=g32(d+n-8);}else *lo=be(d,n);return 0;}
static T32 bp_num(int o){T32 l,h;const T8*d;if(!bp_int(o,&l,&h))return l;if(!bp_obj(o,&h,&d))return h==9;return 0;}
static void bp_log(int o){T32 n,i,l,h;const T8*d;int t=bp_obj(o,&n,&d);
 if(t==1){bp_int(o,&l,&h);lu((T64)h<<32|l);}else if(t==0)ls(n==9?"tak":"nie");else if(t==5){for(i=0;i<n&&i<60&&lbn<sizeof(lb)-1;i++)lb[lbn++]=(char)(d[i]>32&&d[i]<127?d[i]:'_');}
 else if(t==10){ls("[");for(i=0;i<n&&i<20;i++){if(i)ls(" ");l=(T32)ref(d,i);{T32 m;const T8*e;if(bp_obj((int)l,&m,&e)!=5&&bp_obj((int)l,&m,&e)!=1){ls("?");continue;}}bp_log((int)l);}ls("]");}else ls("...");}
/* Nazwy kluczy, a wartosci tylko tych, ktore niczego o telefonie nie zdradzaja. */
static void keys_log(const char*what,int o){static const char*const open[]={"features","osVersion","sourceVersion","timingPort","keepAliveLowPower","type","latencyMs","audioFormat","audioInputFormat","input","dataPort","audioType","timingProtocol","widthPixels","heightPixels","framesPerPacket","controlType","resourceID","entity","permanentEntity","transferType"};
 T32 n,i,k;const T8*d;int v;ls(what);if(bp_obj(o,&n,&d)!=13){lt(" (nie slownik)");return;}
 for(i=0;i<n;i++){ls(" ");v=ref(d,i);bp_log(v);for(k=0;k<sizeof(open)/sizeof(open[0]);k++)if(bp_is(v,open[k])){ls("=");bp_log(ref(d,n+i));}if(lbn>330){le();ls("  ..");}}le();}

/* ---- dzwiek: 100 = glowny, 101 = dodatkowy; PCM 16 bitow (big-endian na laczu) ---- */
static struct {T32 on,ch,rate,cl,chi,lat,seq,has,ts0,t0,kind;T8 key[32];T32 rd,wr,ln,sub;short l[2048];T8 b[65536];} au[2];      /* kind: 0 muzyka i inne, 1 rozmowa, asystent, alarm; l, ln: ostatni pakiet */
static struct {T32 port,seq,ts,ctr,rate,fpp;T8 key[32];} mic;        /* mikrofon radia -> telefon, mono */
/* Bity audioFormat: PCM 8, 16, 24, 32, 44,1 i 48 kHz, kazdy mono i stereo. */
static T32 fmt_rate(T32 f){return f&0xc?8000:f&0x30?16000:f&0xc0?24000:f&0x300?32000:f&0xc00?44100:48000;}
static void ntp(T8*o);
static T32 opt_audio;
static T32 evseq,siri_seq,mode_seq;                                       /* numer ostatniego polecenia do telefonu; numer polecenia o dzwieku, na ktore czekamy */
static T32 num_of(const char*x){T32 n=0;while(*x==' ')x++;while(*x>='0'&&*x<='9')n=n*10+(T32)(*x++-'0');return n;}
static const T8 hid[]={0x05,0x0d,0x09,0x04,0xa1,0x01,
#define FINGER 0x09,0x22,0xa1,0x02,0x09,0x51,0x15,0x00,0x25,0x7f,0x75,0x08,0x95,0x01,0x81,0x02,0x09,0x42,0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x01,0x81,0x02,0x75,0x07,0x95,0x01,0x81,0x03,\
 0x05,0x01,0x09,0x30,0x15,0x00,0x26,WIDTH&255,WIDTH>>8,0x75,0x10,0x95,0x01,0x81,0x02,0x09,0x31,0x26,HEIGHT&255,HEIGHT>>8,0x81,0x02,0x05,0x0d,0xc0
 FINGER,FINGER,0xc0};
/* Odpowiedz na /feedback, gdy gra dzwiek: gdzie jestesmy w probkach kazdego strumienia. */
static T32 feedback(T8*o,T32 cap){int r,l,e;T32 a;if(!au[0].on&&!au[1].on)return 0;
 ndn=0;r=dic();l=kv(r,"streams",arr());for(a=0;a<2;a++)if(au[a].on){e=na(l,dic());kv(e,"type",ni((int)(100+a)));kv(e,"sampleRate",node(1,au[a].rate,0,0));
  if(au[a].has){T8 t[8];T64 ns=(T64)now_*1000000U;T32 el=now_-au[a].t0;el=el>au[a].lat?el-au[a].lat:0;ntp(t);kv(e,"streamConnectionID",node(1,au[a].cl,au[a].chi,0));kv(e,"timestamp",node(1,g32(t+4),g32(t),0));kv(e,"timestampRawNs",node(1,(T32)ns,(T32)(ns>>32),0));kv(e,"sampleTime",node(1,au[a].ts0+(T32)((T64)el*au[a].rate/1000U),0,0));}}
 return bp_write(o,cap);}
static T32 dispw=WIDTH,disph=HEIGHT;                          /* obraz, o ktory prosimy; dotyk zawsze w 800x480 (telefon przelicza wg opisu urzadzenia HID) */
static void area(int d){kv(d,"widthPixels",ni((int)dispw));kv(d,"heightPixels",ni((int)disph));kv(d,"originXPixels",ni(0));kv(d,"originYPixels",ni(0));}
static T32 info(T8*o,T32 cap){
 int r,a,b,c,i;ndn=0;r=dic();
 kv(r,"sourceVersion",ns(VERSION));kv(r,"features",node(1,opt_audio?0x5653AEE2U:0x5653AEE2U&~0x04540A00U,0x61,0));kv(r,"statusFlags",ni(4));
 kv(r,"model",ns("GEN15"));kv(r,"manufacturer",ns("lab"));kv(r,"name",ns("i40 lab"));kv(r,"deviceID",ns(DEVID));na(kv(r,"bluetoothIDs",arr()),ns("02:48:59:32:37:02"));
 kv(r,"keepAliveLowPower",nb(1));kv(r,"keepAliveSendStatsAsBody",nb(0));kv(r,"rightHandDrive",nb(0));kv(r,"nightMode",nb(0));
 a=kv(r,"modes",dic());b=kv(a,"resources",arr());for(i=1;i<3;i++){c=na(b,dic());kv(c,"resourceID",ni(i));kv(c,"transferType",ni(1));kv(c,"transferPriority",ni(100));kv(c,"takeConstraint",ni(100));kv(c,"borrowConstraint",ni(100));kv(c,"unborrowConstraint",ni(100));}
 b=kv(a,"appStates",arr());c=na(b,dic());kv(c,"appStateID",ni(2));kv(c,"state",nb(0));c=na(b,dic());kv(c,"appStateID",ni(1));kv(c,"speechMode",ni(-1));c=na(b,dic());kv(c,"appStateID",ni(3));kv(c,"state",nb(0));
 b=kv(r,"extendedFeatures",arr());na(b,ns("vocoderInfo"));na(b,ns("enhancedRequestCarUI"));
 a=na(kv(r,"displays",arr()),dic());kv(a,"uuid",ns(DISPLAY));kv(a,"type",ni(110));kv(a,"widthPixels",ni((int)dispw));kv(a,"heightPixels",ni((int)disph));kv(a,"widthPixelsMax",ni((int)dispw));kv(a,"heightPixelsMax",ni((int)disph));
 kv(a,"widthPhysical",ni(155));kv(a,"heightPhysical",ni(93));kv(a,"maxFPS",ni(fps?(int)fps:30));kv(a,"features",ni(8));kv(a,"primaryInputDevice",ni(1));
 b=na(kv(a,"viewAreas",arr()),dic());kv(b,"viewAreaIndex",ni(0));area(b);kv(b,"viewAreaTransitionControl",nb(0));kv(b,"viewAreaStatusBarEdge",ni(0));kv(b,"viewAreaSupportsFocusTransfer",nb(0));
 c=kv(b,"safeArea",dic());area(c);kv(c,"drawUIOutsideSafeArea",nb(1));kv(a,"initialViewArea",ni(0));kv(a,"adjacentViewAreas",arr());
 if(opt_audio){static const char*const lat[]={0,"default","media","telephony","speechRecognition","alert",0,"default"};
  static const struct{int t,mic;const char*k;}f[]={{100,1,"compatibility"},{101,0,"compatibility"},{100,1,"default"},{100,0,"alert"},{100,0,"media"},{100,1,"telephony"},{100,1,"speechRecognition"},{101,0,"default"}};
  b=kv(r,"audioLatencies",arr());for(i=0;i<8;i++){c=na(b,dic());kv(c,"type",ni(i<6?100:101));kv(c,"inputLatencyMicros",ni(0));kv(c,"outputLatencyMicros",ni(0));if(lat[i])kv(c,"audioType",ns(lat[i]));}
  b=kv(r,"audioFormats",arr());for(i=0;i<8;i++){c=na(b,dic());kv(c,"type",ni(f[i].t));kv(c,"audioType",ns(f[i].k));kv(c,"audioOutputFormats",ni(f[i].mic?0xc010:0xc000));if(f[i].mic)kv(c,"audioInputFormats",ni(0x10));}}
 a=na(kv(r,"hidDevices",arr()),dic());kv(a,"uuid",ns("2a2a2a2a"));kv(a,"name",ns("Touch Screen"));kv(a,"hidVendorID",ni(2));kv(a,"hidProductID",ni(1));kv(a,"hidCountryCode",ni(0));kv(a,"displayUUID",ns(DISPLAY));kv(a,"hidDescriptor",node(3,sizeof(hid),0,hid));
 return bp_write(o,cap);
}

/* ---- TLV8 i parowanie ---- */
static T32 tlv(const T8*d,T32 n,T32 type,T8*o,T32 cap){T32 i=0,k=0,in=0;while(i+2<=n&&i+2+d[i+1]<=n){T32 l=d[i+1];if(d[i]==type){if(k+l>cap)return 0;memcpy(o+k,d+i+2,l);k+=l;in=1;if(l<255)return k;}else if(in)return k;i+=2+l;}return k;}
static T32 tput(T8*o,T32 p,T32 type,const T8*d,T32 n){do{T32 k=MIN(n,255);o[p++]=(T8)type;o[p++]=(T8)k;memcpy(o+p,d,k);p+=k;d+=k;n-=k;}while(n);return p;}
static T32 terr(T8*o,T8 state){T8 e=2;return tput(o,tput(o,0,6,&state,1),7,&e,1);}
static T32 want_crypt,fresh;static T32 transient;
static T32 pair_setup(const T8*d,T32 n,T8*o){
 T8 state=0,x[1024],y[256],key[32],nn[12],sg[64];T32 p,k,t=TICK();
 tlv(d,n,6,&state,1);
 if(state==1){T8 f[4]={0};tlv(d,n,0x13,f,4);transient=(f[0]&0x10)!=0;state=2;p=tput(o,0,6,&state,1);p=tput(o,p,3,pB,384);lt(transient?"pair-setup M1, wersja skrocona":"pair-setup M1");return tput(o,p,2,salt,16);}
 if(state==3){T8 A[384],M[64],m2[64];k=tlv(d,n,3,A,384);p=tlv(d,n,4,M,64);if(!k||p!=64||srp_proof(A,k,M,m2)){lt("pair-setup M3: zly dowod");return terr(o,4);}
  state=4;ls("pair-setup M3: dowod telefonu dobry, ms ");lu(TICK()-t);le();if(transient){memcpy(secret,K,64);secn=64;want_crypt=1;st[S_PAIRED]=1;}return tput(o,tput(o,0,6,&state,1),4,m2,64);}
 if(state==5){T8 id[64],lp[32],m[160];k=tlv(d,n,5,x,sizeof(x));kdf(key,K,64,"Pair-Setup-Encrypt-Salt","Pair-Setup-Encrypt-Info");label(nn,"PS-Msg05");
  if(k<16||unseal(key,nn,0,0,x,k,x)){lt("pair-setup M5: nie da sie odszyfrowac");return terr(o,6);}
  k-=16;p=tlv(x,k,1,id,64);if(!p||tlv(x,k,3,lp,32)!=32||tlv(x,k,10,sg,64)!=64){lt("pair-setup M5: brak pol");return terr(o,6);}
  kdf(m,K,64,"Pair-Setup-Controller-Sign-Salt","Pair-Setup-Controller-Sign-Info");memcpy(m+32,id,p);memcpy(m+32+p,lp,32);
  if(cp_ed_check(sg,m,64+p,lp)){lt("pair-setup M5: zly podpis telefonu");return terr(o,6);}
  memcpy(cid,id,p);cidn=p;memcpy(cpk,lp,32);fresh=1;st[S_PAIRED]=1;
  kdf(m,K,64,"Pair-Setup-Accessory-Sign-Salt","Pair-Setup-Accessory-Sign-Info");memcpy(m+32,DEVID,17);memcpy(m+49,pk,32);cp_ed_sign(sg,m,81,seed,pk);
  k=tput(y,0,1,(const T8*)DEVID,17);k=tput(y,k,3,pk,32);k=tput(y,k,10,sg,64);label(nn,"PS-Msg06");seal(key,nn,0,0,y,k,x);
  state=6;ls("pair-setup M5: telefon sparowany, ms ");lu(TICK()-t);le();return tput(o,tput(o,0,6,&state,1),5,x,k+16);}
 lt("pair-setup: nieznany etap");return terr(o,(T8)(state+1));
}
static T32 pair_verify(const T8*d,T32 n,T8*o){
 static T8 es[32],ep[32],pp[32],sh[32],key[32];static T32 step;T8 state=0,x[512],y[256],m[160],sg[64],id[64],nn[12],z=0;T32 k,p,i,t=TICK();
 tlv(d,n,6,&state,1);
 if(state==1){step=0;if(tlv(d,n,3,pp,32)!=32||CPT_Random(es,32))return terr(o,2);
  cp_x25519(ep,es,0);cp_x25519(sh,es,pp);for(i=0;i<32;i++)z|=sh[i];if(!z)return terr(o,2);
  kdf(key,sh,32,"Pair-Verify-Encrypt-Salt","Pair-Verify-Encrypt-Info");memcpy(m,ep,32);memcpy(m+32,DEVID,17);memcpy(m+49,pp,32);cp_ed_sign(sg,m,81,seed,pk);
  k=tput(y,0,1,(const T8*)DEVID,17);k=tput(y,k,10,sg,64);label(nn,"PV-Msg02");seal(key,nn,0,0,y,k,x);step=1;state=2;p=tput(o,0,6,&state,1);p=tput(o,p,3,ep,32);
  ls("pair-verify M1, ms ");lu(TICK()-t);le();return tput(o,p,5,x,k+16);}
 if(state==3&&step){step=0;k=tlv(d,n,5,x,sizeof(x));label(nn,"PV-Msg03");if(k<16||unseal(key,nn,0,0,x,k,x)){lt("pair-verify M3: nie da sie odszyfrowac");return terr(o,4);}
  k-=16;p=tlv(x,k,1,id,64);if(!p||tlv(x,k,10,sg,64)!=64||p!=cidn||memcmp(id,cid,p)){lt("pair-verify M3: nieznany telefon, potrzebne nowe parowanie");return terr(o,4);}
  memcpy(m,pp,32);memcpy(m+32,id,p);memcpy(m+32+p,ep,32);if(cp_ed_check(sg,m,64+p,cpk)){lt("pair-verify M3: zly podpis telefonu");return terr(o,4);}
  memcpy(secret,sh,32);secn=32;want_crypt=1;state=4;ls("pair-verify: telefon potwierdzony, ms ");lu(TICK()-t);le();return tput(o,0,6,&state,1);}
 return terr(o,(T8)(state+1));
}

/* ---- MFi-SAP: drugi podpis ukladu ---- */
static T8 cert[1920],sap_e[32],sap_k[20],sap_i[20],sap_d[20];static T32 certn,need,need_t;static char hold_cseq[16];
int CPT_AirMac(const T8*p,T32 n){static const char h[]="0123456789abcdef";T32 i;if(n!=6)return -1;for(i=0;i<6;i++){MAC[i]=p[i];DEVID[3*i]=h[p[i]>>4];DEVID[3*i+1]=h[p[i]&15];}
 US[8]=p[0]^2;US[9]=p[1];US[10]=p[2];US[11]=0xff;US[12]=0xfe;US[13]=p[3];US[14]=p[4];US[15]=p[5];return 0;}
/* Tekst dla CarPlayStartSession: 0 = adres IPv6 bez strefy, 1 = identyfikator urzadzenia. */
int CPT_AirId(T32 what,T8*o,T32 cap){static const char h[]="0123456789abcdef";T32 k=0,i,v;int b;if(cap<40)return 0;if(what){memcpy(o,DEVID,18);return 17;}
 memcpy(o,"fe80:",5);k=5;for(i=8;i<16;i+=2){v=(T32)US[i]<<8|US[i+1];o[k++]=':';for(b=12;b>0&&!(v>>b);b-=4);for(;b>=0;b-=4)o[k++]=h[(v>>b)&15];}o[k]=0;return (int)k;}
int CPT_AirCert(const T8*p,T32 n){if(n>sizeof(cert))return -1;memcpy(cert,p,n);certn=n;return 0;}
static int auth_start(const T8*d,T32 n){T8 s[32],sh[32],m[64],z=0;T32 i;
 if(n!=33||d[0]!=1||!certn){ls("auth-setup: nieznana postac, bajtow ");lu(n);ls(" pierwszy ");lu(n?d[0]:0);le();return -1;}
 if(CPT_Random(s,32))return -1;
 cp_x25519(sap_e,s,0);cp_x25519(sh,s,d+1);for(i=0;i<32;i++)z|=sh[i];if(!z)return -1;
 memcpy(m,sap_e,32);memcpy(m+32,d+1,32);mbedtls_sha1(m,64,sap_d);                                   /* uklad 2.0: SHA-1, 20 B */
 memcpy(m,"AES-KEY",7);memcpy(m+7,sh,32);mbedtls_sha1(m,39,sap_k);memcpy(m,"AES-IV",6);memcpy(m+6,sh,32);mbedtls_sha1(m,38,sap_i);need=1;need_t=TICK();return 0;}
int CPT_AirNeed(T8*o,T32 cap){if(need!=1||cap<20)return 0;need=2;memcpy(o,sap_d,20);return 20;}

/* ---- RTSP ---- */
static T8 out[12288];
static void reply(CONN*c,const char*code,const char*cseq,const char*type,const T8*b,T32 n){
 static T8 m[12800];char num[12];T32 k=0,i,v=n;const char*x;
#define PUT(s_) for(x=(s_);*x;)m[k++]=(T8)*x++
 PUT("RTSP/1.0 ");PUT(code);PUT("\r\nContent-Length: ");i=11;num[11]=0;do{T32 q=v/10;num[--i]=(char)('0'+(v-q*10));v=q;}while(v);PUT(num+i);
 if(n){PUT("\r\nContent-Type: ");PUT(type);}
 if(cseq[0]){PUT("\r\nCSeq: ");PUT(cseq);}
 PUT("\r\nServer: AirTunes/" VERSION "\r\n\r\n");if(n)memcpy(m+k,b,n);
 say(c,m,k+n);
}
#define PLIST "application/x-apple-binary-plist"
#define TLV "application/pairing+tlv8"
#define OK "200 OK"
static void handle(CONN*c);
int CPT_AirSigned(const T8*p,T32 n){T32 k=32;mbedtls_aes_context a;size_t off=0;T8 ctr[16],blk[16];
 if(need!=2)return -1;
 need=0;CTRL->hold=0;if(CTRL->up!=2)return -1;
 if(!n||n>256){lt("auth-setup: uklad nie podpisal");reply(CTRL,"500 Internal Server Error",hold_cseq,"",0,0);handle(CTRL);return 0;}
 memcpy(out,sap_e,32);w32(out+k,certn);k+=4;memcpy(out+k,cert,certn);k+=certn;w32(out+k,n);k+=4;
 mbedtls_aes_init(&a);mbedtls_aes_setkey_enc(&a,sap_k,128);memcpy(ctr,sap_i,16);mbedtls_aes_crypt_ctr(&a,n,&off,ctr,blk,p,out+k);mbedtls_aes_free(&a);k+=n;
 st[S_AUTH]=1;ls("auth-setup: odpowiedz z podpisem ukladu wyslana, ms ");lu(TICK()-need_t);le();reply(CTRL,OK,hold_cseq,"application/octet-stream",out,k);handle(CTRL);return 0;}
static T32 setup(const T8*d,T32 n){
 int r=bp_open(d,n),s=bp_get(r,"streams"),a,e;T32 cnt,i,lo,hi;const T8*l;
 if(r<0){lt("SETUP: nieczytelna tresc");return 0;}
 if(s<0){T32 ka=bp_num(bp_get(r,"keepAliveLowPower"));keys_log("SETUP sesji:",r);st[S_SETUP]++;ndn=0;a=dic();kv(a,"eventPort",ni(P_EVT));kv(a,"timingPort",ni(P_TIME));if(ka)kv(a,"keepAlivePort",ni(P_KEEP));na(kv(a,"enabledFeatures",arr()),ns("viewAreas"));return bp_write(out,sizeof(out));}
 ndn=0;a=dic();e=kv(a,"streams",arr());if(bp_obj(s,&cnt,&l)!=10)cnt=0;
 for(i=0;i<cnt&&i<8;i++){int x=ref(l,i),o;T32 ty=bp_num(bp_get(x,"type"));keys_log("SETUP strumienia:",x);bp_int(bp_get(x,"streamConnectionID"),&lo,&hi);
  if(ty==110){char q[48]="DataStream-Salt";T64 v=(T64)hi<<32|lo;char t[24];int k=0,j=15;do{T64 z=v/10;t[k++]=(char)('0'+(int)(v-z*10));v=z;}while(v);while(k)q[j++]=t[--k];q[j]=0;
   kdf(skey,secret,secn,q,"DataStream-Output-Encryption-Key");skeyed=1;st[S_SCREEN]++;o=na(e,dic());kv(o,"type",ni(110));kv(o,"dataPort",ni(P_SCR));}
  else if((ty==100||ty==101)&&opt_audio){T32 p=P_AUD+2*(ty-100),w=ty-100,f=bp_num(bp_get(x,"audioFormat"));st[S_AUDIO]++;
   {char q[48]="DataStream-Salt",t[24];T64 v=(T64)hi<<32|lo;int k=0,j=15;do{T64 z=v/10;t[k++]=(char)('0'+(int)(v-z*10));v=z;}while(v);while(k)q[j++]=t[--k];q[j]=0;kdf(au[w].key,secret,secn,q,"DataStream-Output-Encryption-Key");
    if(!w){mic.port=bp_num(bp_get(x,"dataPort"));mic.seq=mic.ts=mic.ctr=0;mic.rate=bp_num(bp_get(x,"audioInputFormat"));mic.rate=fmt_rate(mic.rate?mic.rate:f);mic.fpp=bp_num(bp_get(x,"framesPerPacket"));if(!mic.fpp)mic.fpp=mic.rate/50;while(mic.fpp>700)mic.fpp/=2;      /* 20 ms, chyba ze sie nie miesci w ramce */
     if(mic.port){ls("mikrofon: telefon czeka na ");lu(mic.rate);ls(" Hz, probek w pakiecie ");lu(mic.fpp);le();}
     kdf(mic.key,secret,secn,q,"DataStream-Input-Encryption-Key");}}
   {int m=bp_get(x,"audioType");au[w].kind=m>=0&&(bp_is(m,"telephony")||bp_is(m,"speechRecognition")||bp_is(m,"alert"));}
   au[w].ch=f&0x5554?1:2;au[w].rate=fmt_rate(f);au[w].ln=0;au[w].cl=lo;au[w].chi=hi;au[w].lat=bp_num(bp_get(x,"audioLatencyMs"));au[w].has=au[w].rd=au[w].wr=0;au[w].on=1;o=na(e,dic());kv(o,"type",ni((int)ty));kv(o,"dataPort",ni((int)p));kv(o,"controlPort",ni((int)p+1));kv(o,"streamConnectionID",node(1,lo,hi,0));}
 }
 return bp_write(out,sizeof(out));
}
static int same(const char*a,const char*b){return !strcmp(a,b);}
static int hdr(const char*l,const char*name){while(*name){char c=*l++;if(c>='A'&&c<='Z')c=(char)(c+32);if(c!=*name++)return 0;}return *l==':';}
static void handle(CONN*c){
 static T32 noted;
 while(!c->hold&&c->up==2){
  char line[200],method[16]="",path[64]="",cseq[16]="";T32 i,k,he=0,cl=0,first=1,n;const T8*b;int log_h;
  for(i=0;i+3<c->rn;i++)if(!memcmp(c->rq+i,"\r\n\r\n",4)){he=i+4;break;}
  if(!he){if(c->rn>8192)drop(c,"za dlugi naglowek");return;}
  log_h=c==CTRL&&noted<3;if(log_h)ls("  naglowki:");
  for(i=0;i<he-2;){
   for(k=0;i<he-2&&!(c->rq[i]=='\r'&&c->rq[i+1]=='\n');i++)if(k<199)line[k++]=(char)(c->rq[i]>=32&&c->rq[i]<127?c->rq[i]:'.');
   line[k]=0;i+=2;
   if(first){T32 j=0,m=0,s;first=0;while(line[j]&&line[j]!=' '&&m<15)method[m++]=line[j++];method[m]=0;while(line[j]&&line[j]!=' ')j++;if(line[j])j++;
    s=j;while(line[j]&&line[j]!=' ')j++;                       /* adres i numer sesji pomijamy: zostaje ostatni czlon */
    {T32 z=j;while(z>s&&line[z-1]!='/')z--;if(z>s)z--;for(m=0;z<j&&m<63;)path[m++]=line[z++];path[m]=0;}continue;}
   if(hdr(line,"content-length")){const char*v=line+15;while(*v==' ')v++;while(*v>='0'&&*v<='9'&&cl<1000000)cl=cl*10+(T32)(*v++-'0');}
   else if(hdr(line,"cseq")){const char*v=line+5;T32 m=0;while(*v==' ')v++;while(*v&&m<15)cseq[m++]=*v++;cseq[m]=0;}
   if(log_h){T32 m=0;char w=0;ls(" ");while(line[m]&&line[m]!=':'){w=line[m+1];line[m+1]=0;ls(line+m);line[++m]=w;}if(hdr(line,"content-type")||hdr(line,"x-apple-hkp")||hdr(line,"x-apple-at")||hdr(line,"user-agent"))ls(line+m);}
  }
  if(cl>RQ-he){drop(c,"za duze zadanie");lbn=0;return;}
  if(c->rn<he+cl){lbn=0;return;}
  if(log_h){le();noted++;}
  b=c->rq+he;n=0;
  if(c!=CTRL){if(mode_seq&&!strncmp(method,"RTSP/",5)&&num_of(cseq)==mode_seq){mode_seq=0;ls("przejecie dzwieku, odpowiedz telefonu: ");lt(path);}
   if(siri_seq&&!strncmp(method,"RTSP/",5)&&(num_of(cseq)==siri_seq||num_of(cseq)==siri_seq-1)){ls("Siri, odpowiedz telefonu: ");lt(path);if(num_of(cseq)==siri_seq)siri_seq=0;}
   if(strncmp(method,"RTSP/",5)){ls("zdarzenie od telefonu: ");lt(method);reply(c,OK,cseq,"",0,0);}}
  else if(same(path,"/pair-setup")){n=pair_setup(b,cl,out);reply(c,OK,cseq,TLV,out,n);}
  else if(same(path,"/pair-verify")){n=pair_verify(b,cl,out);reply(c,OK,cseq,TLV,out,n);}
  else if(same(path,"/auth-setup")){if(!auth_start(b,cl)){memcpy(hold_cseq,cseq,16);c->hold=1;}else reply(c,"400 Bad Request",cseq,"",0,0);}
  else if(same(path,"/fp-setup")){lt("fp-setup: nieobslugiwane");reply(c,"404 Not Found",cseq,"",0,0);}
  else if(!c->enc){ls("zadanie przed szyfrowaniem: ");ls(method);ls(" ");lt(path);if(same(path,"/info")){n=info(out,sizeof(out));reply(c,OK,cseq,PLIST,out,n);}else reply(c,same(method,"OPTIONS")?OK:"470 Connection Authorization Required",cseq,"",0,0);}
  else if(same(method,"SETUP")){n=setup(b,cl);if(n)reply(c,OK,cseq,PLIST,out,n);else reply(c,"400 Bad Request",cseq,"",0,0);}
  else if(same(path,"/info")){n=info(out,sizeof(out));st[S_INFO]++;ls("/info: wyslano opis radia, bajtow ");lu(n);ls(", obraz ");lu(dispw);ls("x");lu(disph);ls(opt_audio?", z dzwiekiem":", bez dzwieku");le();reply(c,OK,cseq,PLIST,out,n);}
  else{if(same(method,"RECORD")){st[S_RECORD]++;lt("RECORD");}
   else if(same(path,"/feedback")){st[S_FEEDBACK]++;n=feedback(out,sizeof(out));}
   else if(same(method,"TEARDOWN")){int r=bp_open(b,cl),s=cl?bp_get(r,"streams"):-1;T32 q;const T8*l;st[S_TEARDOWN]++;ls("TEARDOWN");if(s>=0&&bp_obj(s,&q,&l)==10)for(i=0;i<q&&i<4;i++){T32 ty=bp_num(bp_get(ref(l,i),"type"));ls(" ");lu(ty);if(ty==100||ty==101)au[ty-100].on=0;if(ty==100)mic.port=0;}else ls(" calosci");le();}
   else{int r=cl?bp_open(b,cl):-1,t=r<0?-1:bp_get(r,"type");if(t>=0&&bp_is(t,"requestUI"))st[S_UI]++;if(t>=0&&bp_is(t,"modesChanged")){static T32 z;T32 q;const T8*l;int s=bp_get(bp_get(r,"params"),"resources");if(s>=0&&bp_obj(s,&q,&l)==10)for(i=0;i<q&&i<4&&z<40;i++,z++)keys_log("  wlasciciel:",ref(l,i));}ls("zadanie: ");ls(method);ls(" ");ls(path);if(t>=0){ls(" ");bp_log(t);}le();}
   if(n)reply(c,OK,cseq,PLIST,out,n);else reply(c,OK,cseq,"",0,0);}
  memmove(c->rq,c->rq+he+cl,c->rn-he-cl);c->rn-=he+cl;
  if(want_crypt&&c==CTRL){want_crypt=0;crypt_on(c,"Control-Salt","Control-Write-Encryption-Key","Control-Read-Encryption-Key");st[S_VERIFIED]=1;
   if(c->rn){k=c->rn;if(k>sizeof(c->eb))k=sizeof(c->eb);memcpy(c->eb,c->rq,k);c->en=k;c->rn=0;}
   return;}
 }
}
static void ctl_feed(CONN*c,const T8*d,T32 n){
 while(n||c->enc){
  T32 k;if(!c->enc){k=MIN(n,RQ-c->rn);if(!k){drop(c,"pelny bufor zadan");return;}memcpy(c->rq+c->rn,d,k);c->rn+=k;d+=k;n-=k;handle(c);if(c->up!=2)return;continue;}
  k=MIN(n,(T32)sizeof(c->eb)-c->en);memcpy(c->eb+c->en,d,k);c->en+=k;d+=k;n-=k;
  for(;;){T32 l;T8 nn[12];if(c->en<2)break;l=c->eb[0]|(T32)c->eb[1]<<8;if(l>16384){drop(c,"zla ramka szyfrowana");return;}
   if(c->en<l+18)break;
   if(l>RQ-c->rn){drop(c,"pelny bufor zadan");return;}
   ctrn(nn,c->rc);if(unseal(c->kr,nn,c->eb,2,c->eb+2,l+16,c->rq+c->rn)){drop(c,"ramka nie przeszla weryfikacji");return;}
   c->rc++;c->rn+=l;memmove(c->eb,c->eb+l+18,c->en-l-18);c->en-=l+18;handle(c);if(c->up!=2)return;}
  if(!n)return;
 }
}

/* ---- obraz ---- */
#define VQ 1048576
static T8 vq[VQ];static T32 vh,vn;                         /* wpisy: dlugosc, flagi, dane; wpis nie jest dzielony na koncu */
static T32 skipidr,frame_no;
static T8*v_room(T32 need_){T32 t=(vh+vn)%VQ,w;need_=(need_+11)&~3U;if(vn+need_>VQ)return 0;
 if(t>=vh&&VQ-t<need_&&!(vn==0)){w=VQ-t;if(vn+w+need_>VQ)return 0;if(w>=8){*(T32*)(vq+t)=0xffffffffU;}vn+=w;t=0;}else if(!vn){vh=t=0;}return vq+t;}
/* Pierwsze 4 B: 1 = klatka kluczowa. */
int CPT_AirVideo(T8*o,T32 cap){T32 n;for(;;){if(!vn)return 0;if(VQ-vh<8||*(T32*)(vq+vh)==0xffffffffU){vn-=VQ-vh;vh=0;continue;}break;}
 n=*(T32*)(vq+vh);if(n+4>cap)return -1;memcpy(o,vq+vh+4,4);memcpy(o+4,vq+vh+8,n);n+=8;vn-=(n+3)&~3U;vh=(vh+((n+3)&~3U))%VQ;return (int)(n-8+4);}
static void config(const T8*b,T32 n){T32 i,o,k,q,l;const T8*r=b;T32 rn=n;st[S_CONFIG]++;            /* licznika szyfrowania NIE zerujemy: biegnie przez cale polaczenie, takze po nowej konfiguracji (test version zerowal i obraz stanal) */
 for(i=0;i+4<=n;i++)if(!memcmp(b+i,"avcC",4)){r=b+i+4;rn=n-i-4;break;}else if(!memcmp(b+i,"hvcC",4)){lt("obraz: HEVC, nieobslugiwany");return;}
 if(rn<8||r[0]!=1||(r[4]&3)!=3){ls("obraz: nieznana konfiguracja, bajtow ");lu(n);le();return;}
 {static T8 old[256];static T32 oldn;if(rn==oldn&&!memcmp(old,r,rn)&&cfgn){annexed=0;return;}oldn=rn<=sizeof(old)?rn:0;memcpy(old,r,oldn);}      /* ta sama co poprzednio: bez wpisu w dzienniku */
 st[S_PROFILE]=r[1];st[S_LEVEL]=r[3];cfgn=0;o=5;
 for(q=0;q<2&&o<rn;q++){k=r[o++]&(q?255:31);while(k--&&o+2<=rn){l=g16(r+o);o+=2;if(o+l>rn||cfgn+l+4>sizeof(cfg))break;memcpy(cfg+cfgn,"\0\0\0\1",4);memcpy(cfg+cfgn+4,r+o,l);ls(q?"obraz: PPS ":"obraz: SPS ");lx(r+o,MIN(l,120));le();cfgn+=l+4;o+=l;}}
 ls("obraz: konfiguracja H.264, profil ");lu(r[1]);ls(" ograniczenia ");lu(r[2]);ls(" poziom ");lu(r[3]);le();annexed=0;
}
static void screen_msg(T8*h,T8*b,T32 n){T32 o,l,idr=0,pre;T8*q;
 if(h[4]==1){config(b,n);return;}
 if(h[4]!=0){static T32 z;if(z++<5){ls("obraz: inny pakiet, rodzaj ");lu(h[4]);ls(" bajtow ");lu(n);le();}return;}
 if(n<16||!skeyed){st[S_BADFRAMES]++;return;}
 {static T32 z,min_,had;T32 lo=h[8]|(T32)h[9]<<8|(T32)h[10]<<16|(T32)h[11]<<24,hi=h[12]|(T32)h[13]<<8|(T32)h[14]<<16|(T32)h[15]<<24,ms=hi*1000U+(T32)(((T64)lo*1000)>>32),d=now_-ms;     /* znacznik czasu klatki; opoznienie wzgledem najszybszej klatki polaczenia */
  if(z<4){z++;ls("obraz: naglowek ");lx(h,24);le();}
  if(!st[S_FRAMES])had=0;
  if(!had||(int)(d-min_)<0){had=1;min_=d;}
  st[S_DELAY]=d-min_;}
 {T8 nn[12];int ok=0,t;static T8 plain[SBUF];static const int tries[]={0,0,1,2,-1,3};             /* kolejny numer; potem zero (nowy strumien) i sasiednie */
  for(t=0;t<6&&!ok;t++){T32 c=t==1?0:sctr+(T32)tries[t];if((int)c<0||(t==1&&!sctr))continue;ctrn(nn,c);if(!unseal(skey,nn,h,128,b,n,plain)){ok=1;if(c!=sctr)st[S_RESYNC]++;sctr=c+1;}}
  if(!ok){st[S_BADFRAMES]++;wantidr=1;return;}n-=16;b=plain;}
 st[S_FRAMES]++;st[S_BYTES]+=n;if(st[S_FRAMES]==1){ls("obraz: pierwsza klatka, bajtow ");lu(n);le();}
 for(o=0;o+4<n;o+=4+l){l=g32(b+o);if(!l||l>n-o-4){st[S_BADFRAMES]++;break;}if((b[o+4]&31)==5)idr=1;}
 if(idr){static T32 z;st[S_IDR]++;if(z++<12){ls("obraz: klatka kluczowa, numer ");lu(st[S_FRAMES]);ls(" bajtow ");lu(n);le();}}
 if(skipidr&&!idr){st[S_DROPAU]++;return;}
 pre=idr||!annexed;q=v_room(n+(pre?cfgn:0));if(!q){st[S_DROPAU]++;skipidr=1;wantidr=1;return;}
 skipidr=0;annexed=1;l=0;if(pre){memcpy(q+8,cfg,cfgn);l=cfgn;}
 {T32 m,body=8+l;for(o=0;o+4<n;o+=4+m){m=g32(b+o);if(!m||m>n-o-4)break;memcpy(q+body,"\0\0\0\1",4);memcpy(q+body+4,b+o+4,m);body+=4+m;}l=body-8;}
 ((T32*)q)[0]=l;((T32*)q)[1]=idr;vn+=(l+11)&~3U;frame_no++;
}
static void scr_feed(const T8*d,T32 n){
 while(n){T32 z,k;
  if(sbn<128){k=MIN(n,128-sbn);memcpy(sb+sbn,d,k);sbn+=k;d+=k;n-=k;if(sbn<128)return;}
  z=sb[0]|(T32)sb[1]<<8|(T32)sb[2]<<16|(T32)sb[3]<<24;if(z>SBUF-128){drop(SCR,"za duza klatka");return;}
  k=MIN(n,128+z-sbn);memcpy(sb+sbn,d,k);sbn+=k;d+=k;n-=k;if(sbn<128+z)return;
  screen_msg(sb,sb+128,z);sbn=0;}
}

/* ---- odbior ---- */
static void feed(CONN*c,const T8*d,T32 n){st[S_RXTCP]+=n;if(c==SCR)scr_feed(d,n);else ctl_feed(c,d,n);}
static void data_in(CONN*c,T32 seq,const T8*d,T32 n){
 int off=(int)(seq-c->rcv);T32 i,k,a,b;
 if(off<0){if(n<=(T32)-off){c->ack=1;return;}d-=off;n-=(T32)-off;off=0;}
 if(off){if((T32)off+n>c->rw)return;st[S_OOO]++;c->dup++;
  a=c->rcv+(T32)off;b=a+n;for(i=0;i<n;i++)c->rb[(a+i)&(c->rw-1)]=d[i];
  for(i=0;i<c->no;)if((int)(c->o[i].a-b)<=0&&(int)(c->o[i].b-a)>=0){if((int)(c->o[i].a-a)<0)a=c->o[i].a;if((int)(c->o[i].b-b)>0)b=c->o[i].b;c->o[i]=c->o[--c->no];i=0;}else i++;
  if(c->no<8){c->o[c->no].a=a;c->o[c->no++].b=b;}return;}
 c->rcv+=n;c->ack=1;feed(c,d,n);
 for(i=0;i<c->no&&c->up==2;)if((int)(c->o[i].a-c->rcv)<=0){b=c->o[i].b;c->o[i]=c->o[--c->no];i=0;while((int)(b-c->rcv)>0&&c->up==2){a=c->rcv&(c->rw-1);k=MIN(b-c->rcv,c->rw-a);c->rcv+=k;feed(c,c->rb+a,k);}}else i++;
}
static void tcp_in(const T8*f,const T8*p,T32 n){
 T32 i,h,fl,seq,ackn,x;CONN*c=0;const T8*ip=f+14;if(n<20)return;
 for(i=0;i<NC;i++)if(cn[i].port==g16(p+2))c=&cn[i];
 h=(p[12]>>4)*4U;if(h<20||h>n)return;fl=p[13];seq=g32(p+4);ackn=g32(p+8);
 if(!c){static T32 z;if((fl&2)&&z++<5){ls("telefon probuje portu ");lu(g16(p+2));le();}return;}
 if(fl&4){if(c->up&&g16(p)==c->pport)drop(c,"telefon zerwal (RST)");return;}
 if(fl&2){
  if(!c->up||c->up==3||g16(p)!=c->pport){
   if(c==CTRL){st[S_CTRL]=1;st[S_SYN]++;need=0;want_crypt=0;skeyed=0;cn[1].up=cn[2].up=0;lt("telefon polaczyl sie z serwerem AirPlay");}
   else if(!secn){return;}
   memcpy(c->mac,f+6,6);memcpy(c->ip,ip+8,16);c->pport=g16(p);c->rcv=seq+1;c->up=1;CPT_Random((T8*)&c->iss,4);c->una=c->nxt=c->iss+1;c->pwnd=g16(p+14);c->edge=c->rcv;c->ack=c->dup=c->tries=c->no=c->txn=c->enc=c->en=c->rn=c->hold=0;
   if(c==EVT){st[S_EVENT]++;crypt_on(c,"Events-Salt","Events-Read-Encryption-Key","Events-Write-Encryption-Key");lt("telefon otworzyl kanal zdarzen");}
   if(c==SCR){sbn=0;sctr=0;lt("telefon otworzyl kanal obrazu");}
  }
  if(c->up==1)c->synack=1;else c->ack=1;
  return;}
 if(!c->up||g16(p)!=c->pport)return;
 if(fl&16){if(c->up==1&&ackn==c->iss+1)c->up=2;x=ackn-c->una;if(x&&x<=c->txn){memmove(c->tx,c->tx+x,c->txn-x);c->txn-=x;c->una=ackn;if((int)(c->nxt-ackn)<0)c->nxt=ackn;c->last=now_;c->tries=0;}c->pwnd=g16(p+14);}
 if(c->up!=2)return;
 if(n>h)data_in(c,seq,p+h,n-h);
 if((fl&1)&&c->up==2&&seq+n-h==c->rcv){c->rcv++;lt(c==CTRL?"telefon zakonczyl polaczenie sterujace":c==EVT?"telefon zamknal kanal zdarzen":"telefon zamknal kanal obrazu");c->up=3;c->ack=1;if(c==CTRL)st[S_CTRL]=0;}
}
static void ntp(T8*o){T32 ms=now_,s=ms/1000;w32(o,2208988800U+s);w32(o+4,(ms-s*1000)*4294967U);}
/* RTP: 12 B naglowka, szyfrogram, 16 B znacznika, 8 B koncowki nonce; uwierzytelnione dodatkowo bajty 4..11. */
static void au_w(T32 a,int v){T32 q=au[a].wr;au[a].b[q&65535]=(T8)v;au[a].b[(q+1)&65535]=(T8)((T32)v>>8);au[a].wr=q+2;}
/* Probka zastepcza za zgubiony pakiet: ostatni pakiet od konca do poczatku i z powrotem, coraz ciszej. Bez skoku na styku. */
static int au_sub(T32 a,T32 c){T32 m=au[a].ln/au[a].ch,p=au[a].sub%(2*m);int g=256-(int)(au[a].sub*32/m);p=p<m?m-1-p:p-m;return g>0?au[a].l[p*au[a].ch+c]*g>>8:0;}
static void rtp_in(T32 a,const T8*d,T32 n){static T8 pl_[4096];T8 nn[12]={0};T32 q,i,used,c,ch=au[a].ch,mix=0;
 if(!au[a].on||n<37||n-36>sizeof(pl_)){st[S_ABAD]++;return;}
 memcpy(nn+4,d+n-8,8);if(unseal(au[a].key,nn,d+4,8,d+12,n-20,pl_)){st[S_ABAD]++;return;}
 n-=36;q=g16(d+2);if(au[a].has){T32 k=(q-au[a].seq-1)&0xffff;if(k>=0x8000)return;if(k<1000)st[S_ALOST]+=k;
  if(k&&k<=40&&au[a].ln&&au[a].wr-au[a].rd+(k+1)*2*au[a].ln+n<=sizeof(au[a].b)){for(au[a].sub=0;au[a].sub<k*(au[a].ln/ch);au[a].sub++)for(c=0;c<ch;c++)au_w(a,au_sub(a,c));mix=1;}}else{static T32 z;au[a].has=1;au[a].ts0=g32(d+4);au[a].t0=now_;if(z++<6){ls("dzwiek ");lu(100+a);ls(": pierwszy pakiet, bajtow ");lu(n);ls(" kanalow ");lu(au[a].ch);ls(" opoznienie ms ");lu(au[a].lat);le();}}
 au[a].seq=q;st[S_APKT]++;used=au[a].wr-au[a].rd;n&=~(2*ch-1);if(used+n>sizeof(au[a].b))return;
 for(i=0;i<n/2;i+=ch){for(c=0;c<ch;c++){int v=(short)(pl_[2*(i+c)]<<8|pl_[2*(i+c)+1]);if(mix&&i/ch<64){int k=(int)(i/ch);v=(v*k+au_sub(a,c)*(64-k))/64;}au_w(a,v);}au[a].sub++;}
 for(i=0;i<n/2;i++)au[a].l[i]=(short)(pl_[2*i]<<8|pl_[2*i+1]);
 au[a].ln=n/2;}
/* Mikrofon: n bajtow PCM little-endian mono. Bez danych: 0 = telefon nie slucha, inaczej probki w pakiecie << 16 | Hz / 100.
 * RTP: typ 100 (rodzaj strumienia), SSRC 0, liczniki od zera, 20 ms; tak robia dwa dzialajace odbiorniki (xcertplay, LIVI; test version wysylal typ 96). */
int CPT_AirMic(const T8*p,T32 n){T8*o,*u,nn[12]={0};T32 i;if(!mic.port||!au[0].on)return 0;if(!n)return (int)(mic.fpp<<16|mic.rate/100);
 if(n>1400||(n&1)||CTRL->up!=2||(o=pnew())==0)return -1;
 u=o+54;w16(u,P_AUD);w16(u+2,mic.port);w16(u+4,8+12+n+24);u+=8;u[0]=0x80;u[1]=100;w16(u+2,mic.seq++);w32(u+4,mic.ts);w32(u+8,0);mic.ts+=n/2;
 for(i=0;i<n;i+=2){u[12+i]=p[i+1];u[13+i]=p[i];}
 nn[4]=(T8)mic.ctr;nn[5]=(T8)(mic.ctr>>8);nn[6]=(T8)(mic.ctr>>16);nn[7]=(T8)(mic.ctr>>24);mic.ctr++;seal(mic.key,nn,u+4,8,u+12,n,u+12);memcpy(u+12+n+16,nn+4,8);
 pput(l3(o,CTRL->mac,CTRL->ip,17,8+12+n+24,6));st[S_MIC]++;return (int)n;}
/* PCM little-endian strumienia a; pierwsze 4 B wyniku = liczba kanalow, rodzaj, Hz / 100 (16 bitow). 0 = nic. */
int CPT_AirAudio(T32 a,T8*o,T32 cap){T32 n,i;if(a>1||cap<8)return 0;n=MIN(au[a].wr-au[a].rd,cap-4)&~3U;if(!n)return 0;o[0]=(T8)au[a].ch;o[1]=(T8)au[a].kind;o[2]=(T8)(au[a].rate/100);o[3]=(T8)(au[a].rate/100>>8);for(i=0;i<n;i++)o[4+i]=au[a].b[(au[a].rd+i)&65535];au[a].rd+=n;return (int)(n+4);}
static void udp_in(const T8*f,const T8*p,T32 n){T32 dp=g16(p+2);T8*o;if(n<8)return;
 if(dp==P_AUD||dp==P_AUD+2){rtp_in((dp-P_AUD)/2,p+8,n-8);return;}
 if(dp==P_TIME&&n>=40&&(p[9]&0x7f)==(210&0x7f)&&(o=pnew())!=0){T8*u=o+54;memset(u,0,40);w16(u,P_TIME);w16(u+2,g16(p));w16(u+4,40);u[8]=0x80;u[9]=211;u[11]=7;memcpy(u+16,p+32,8);ntp(u+24);ntp(u+32);pput(l3(o,f+6,f+22,17,40,6));}}
/* Usterka radia: z transferu o dlugosci niepodzielnej przez 4 ginie czasem bajt L & ~3 (NOTATKI.md). Miejsce jest znane, wiec wartosc wynika z sumy
 * kontrolnej; TCP nie musi ponawiac, a dzwiek (UDP) nie ma dziury. Tresc i tak sprawdza potem szyfr (Poly1305). */
static T32 hole=~0U;
int CPT_AirHole(T32 at){hole=at;return 0;}
static int mend(const T8*ip,T8*p,T32 l,T32 next,T32 at,T32 x){T32 k=at-54,d;int v;if(at<54||k>=l)return 0;
 d=(65535-x)%65535;if(!(k&1))d=d*256%65535;v=p[k]+(int)d;if(v>255)v-=65535;if(v<0||v>255)return 0;
 x=p[k];p[k]=(T8)v;if(sum(ip,p,l,next)==0xffff)return 1;p[k]=(T8)x;return 0;}
int CPT_AirRx(const T8*f,T32 n){
 const T8*ip=f+14,*p=f+54;T32 l,i,x,at=hole;T8*o;static const T8 all[16]={0xff,2,[15]=1},mall[6]={0x33,0x33,0,0,0,1};
 hole=~0U;if(n<54||f[12]!=0x86||f[13]!=0xdd||(ip[0]>>4)!=6)return 0;
 l=g16(ip+4);if(l+54>n||(ip[6]!=6&&ip[6]!=17&&ip[6]!=58))return 0;
 x=sum(ip,p,l,ip[6]);if(x!=0xffff){if(!mend(ip,(T8*)p,l,ip[6],at,x)){st[S_BADSUM]++;return 0;}st[S_FIXED]++;}
 if(ip[6]==58&&l>=8){int us=!memcmp(ip+24,US,16);
  if(p[0]==135&&l>=24&&!memcmp(p+8,US,16)&&(o=pnew())!=0){T8*q=o+54,z=0;for(i=0;i<16;i++)z|=ip[8+i];memset(q,0,32);q[0]=136;q[4]=z?0x60:0x20;memcpy(q+8,US,16);q[24]=2;q[25]=1;memcpy(q+26,MAC,6);
   if(z){memcpy(pmac,f+6,6);memcpy(pip,ip+8,16);st[S_PEER]=1;}pput(l3(o,z?f+6:mall,z?ip+8:all,58,32,2));}
  else if(p[0]==128&&us&&l<=1400&&(o=pnew())!=0){memcpy(o+54,p,l);o[54]=129;pput(l3(o,f+6,ip+8,58,l,2));}
  else if(p[0]==129&&us)st[S_PONG]++;
  return 0;}
 if(memcmp(ip+24,US,16))return 0;
 if(ip[6]==6)tcp_in(f,p,l);else udp_in(f,p,l);
 return 0;
}
/* Echo do telefonu (albo do wszystkich, gdy adres nieznany): sprawdzenie sieci przed startem sesji. */
int CPT_AirPing(void){static const T8 all[16]={0xff,2,[15]=1},mall[6]={0x33,0x33,0,0,0,1};static T32 q;T8*o=pnew();if(!o)return -1;memset(o+54,0,16);o[54]=128;w16(o+58,0x4350);w16(o+60,++q);pput(l3(o,st[S_PEER]?pmac:mall,st[S_PEER]?pip:all,58,16,2));return 0;}

/* ---- zdarzenia radia ---- */
static void event(int body){static T8 m[1024],b[600];T32 n=bp_write(b,sizeof(b)),k=0,i,v;char num[12];const char*x;(void)body;if(!n||EVT->up!=2||EVT->txn>16000)return;
 PUT("POST /command RTSP/1.0\r\nContent-Type: " PLIST "\r\nContent-Length: ");v=n;i=11;num[11]=0;do{T32 q=v/10;num[--i]=(char)('0'+(v-q*10));v=q;}while(v);PUT(num+i);
 PUT("\r\nCSeq: ");v=++evseq;i=11;do{T32 q=v/10;num[--i]=(char)('0'+(v-q*10));v=q;}while(v);PUT(num+i);PUT("\r\n\r\n");memcpy(m+k,b,n);say(EVT,m,k+n);}
/* action: 0 dotyk, 1 puszczenie, 2 ruch (jak live103.h) */
int CPT_AirTouch(T32 action,T32 x,T32 y){static T8 r[12];int d;if(EVT->up!=2)return -1;memset(r,0,12);r[6]=1;r[1]=action!=1;r[2]=(T8)x;r[3]=(T8)(x>>8);r[4]=(T8)y;r[5]=(T8)(y>>8);
 ndn=0;d=dic();kv(d,"type",ns("hidSendReport"));kv(d,"uuid",ns("2a2a2a2a"));kv(d,"hidReport",node(3,12,0,r));event(d);st[S_TOUCH]++;return 0;}
/* Zmiana wlasciciela glownego dzwieku (zasob 2): take 1 = radio bierze go na zyczenie kierowcy, wiec telefon zatrzymuje muzyke; 0 = oddaje.
 * Telefon moze go odebrac, gdy uzytkownik wcisnie graj. Nazwy i liczby jak w /info; z prawdziwym iPhone'em niesprawdzone, odpowiedz trafia do dziennika. */
static int modes(T32 take){int d,p,r;if(EVT->up!=2)return -1;ndn=0;d=dic();kv(d,"type",ns("changeModes"));p=kv(d,"params",dic());r=na(kv(p,"resources",arr()),dic());kv(r,"resourceID",ni(2));kv(r,"transferType",ni(take?1:2));
 if(take){kv(r,"transferPriority",ni(500));kv(r,"takeConstraint",ni(500));kv(r,"borrowConstraint",ni(100));}
 kv(p,"reasonStr",ns(take?"other source":"back"));event(d);mode_seq=evseq;return 0;}
/* Przycisk glosu na kierownicy: Siri. Nazwa polecenia i liczby (najpierw 2, potem 3) jak w otwartych odbiornikach CarPlay; z prawdziwym iPhone'em niesprawdzone,
 * odpowiedz telefonu trafia do dziennika. */
static int siri(void){int d;T32 i;if(EVT->up!=2)return -1;for(i=2;i<4;i++){ndn=0;d=dic();kv(d,"type",ns("requestSiri"));kv(kv(d,"params",dic()),"siriAction",ni((int)i));event(d);}siri_seq=evseq;return 0;}
/* 0: wstrzymanie okna obrazu (1 = stoj, 0 = dalej, 2 = zwykle duze okno); 1: maxFPS w nastepnym opisie radia; 2: zerwanie polaczen (RST), potem AirReset; 3: szerokosc obrazu w nastepnym opisie (800 albo 640); 4: 1 = radio bierze dzwiek (telefon pauzuje), 0 = oddaje; 5: Siri. */
int CPT_AirMode(T32 what,T32 v){T32 i;
 if(!what){if(v==2){paused=paused_small=0;}else{paused_small=1;if(paused&&!v)SCR->ack=1;paused=v;}}
 else if(what==1)fps=v;
 else if(what==4)return modes(v);
 else if(what==5)return siri();
 else if(what==3){dispw=v==640?640:WIDTH;disph=v==640?384:HEIGHT;}
 else for(i=0;i<NC;i++){CONN*c=&cn[i];T8*o;if(c->up&&(o=pnew())!=0){T32 n=seg(c,o,0x14,c->nxt,0,0);pput(n);c->up=0;if(i==CTRL-cn)st[S_CTRL]=0;}}
 return 0;}
int CPT_AirKeyFrame(void){int d;if(EVT->up!=2)return -1;wantidr=0;ndn=0;d=dic();kv(d,"type",ns("forceKeyFrame"));kv(d,"params",dic());event(d);return 0;}

/* ---- poczatek ---- */
static void reset(void){T32 i;for(i=0;i<NC;i++){cn[i].up=0;cn[i].port=P_CTRL+i;}cn[0].rb=rb0;cn[0].rw=12288;cn[1].rb=rb1;cn[1].rw=12288;cn[2].rb=rb2;cn[2].rw=65536;
 memset(st,0,sizeof(st));secn=skeyed=sctr=sbn=cfgn=need=want_crypt=pqn=pqh=vn=vh=evseq=skipidr=wantidr=annexed=mode_seq=siri_seq=au[0].on=au[1].on=mic.port=0;}
int CPT_AirReset(T32 audio){opt_audio=audio;reset();return 0;}
#define SAVE 168
/* p = zapis z CPT_AirSave albo pusty: wtedy nowa tozsamosc. Liczy z gory SRP. */
int CPT_AirInit(const T8*p,T32 n){int r;static const char h[]="0123456789abcdef";T32 i;
 if(n==SAVE&&!memcmp(p,"CPA1",4)&&p[36]<=64){memcpy(seed,p+4,32);cidn=p[36];memcpy(cid,p+40,64);memcpy(cpk,p+104,32);}
 else{cidn=0;if((r=CPT_Random(seed,32))!=0)return r;}
 cp_ed_public(pk,seed);for(i=0;i<32;i++){pkhex[2*i]=h[pk[i]>>4];pkhex[2*i+1]=h[pk[i]&15];}
 reset();lgn=0;if(!inited&&(r=srp_init())!=0)return r;
 inited=1;return 0;}
int CPT_AirSave(T8*o,T32 cap){if(cap<SAVE)return 0;memset(o,0,SAVE);memcpy(o,"CPA1",4);memcpy(o+4,seed,32);o[36]=(T8)cidn;memcpy(o+40,cid,64);memcpy(o+104,cpk,32);return SAVE;}
int CPT_AirKey(T8*o,T32 cap){if(cap<65||!inited)return 0;memcpy(o,pkhex,65);return 64;}
int CPT_AirStat(T8*o,T32 cap){if(cap<sizeof(st))return 0;st[S_NEEDKEY]=wantidr;memcpy(o,st,sizeof(st));return sizeof(st);}
