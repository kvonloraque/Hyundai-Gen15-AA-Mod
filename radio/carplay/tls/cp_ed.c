/* X25519 (RFC 7748) i Ed25519 (RFC 8032) dla parowania AirPlay. Uklad obliczen jak w TweetNaCl (domena publiczna): cialo 2^255-19 w 16 slowach po 16 bitow.
 * Mbed TLS nie ma Ed25519. Bez zaleznosci od czasu od danych tajnych (cswap, brak skokow). SHA-512 z Mbed TLS. */
#include "mbedtls/sha512.h"
#include <string.h>
#include "cp_ed.h"
typedef long long LL;typedef LL gf[16];typedef unsigned char u8;
#define F(i,n) for(i=0;i<(n);i++)
static const gf gf0,gf1={1},k121665={0xdb41,1};
static const gf D={0x78a3,0x1359,0x4dca,0x75eb,0xd8ab,0x4141,0xa4d,0x70,0xe898,0x7779,0x4079,0x8cc7,0xfe73,0x2b6f,0x6cee,0x5203};
static const gf D2={0xf159,0x26b2,0x9b94,0xebd6,0xb156,0x8283,0x149a,0xe0,0xd130,0xeef3,0x80f2,0x198e,0xfce7,0x56df,0xd9dc,0x2406};
static const gf X={0xd51a,0x8f25,0x2d60,0xc956,0xa7b2,0x9525,0xc760,0x692c,0xdc5c,0xfdd6,0xe231,0xc0a4,0x53fe,0xcd6e,0x36d3,0x2169};
static const gf Y={0x6658,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666};
static const gf I={0xa0b0,0x4a0e,0x1b27,0xc4ee,0xe478,0xad2f,0x1806,0x2f43,0xd7a7,0x3dfb,0x99,0x2b4d,0xdf0b,0x4fc1,0x2480,0x2b83};
static const LL L[32]={0xed,0xd3,0xf5,0x5c,0x1a,0x63,0x12,0x58,0xd6,0x9c,0xf7,0xa2,0xde,0xf9,0xde,0x14,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0x10};
static void set(gf r,const gf a){int i;F(i,16)r[i]=a[i];}
static void car(gf o){int i;LL c;F(i,16){o[i]+=1LL<<16;c=o[i]>>16;o[(i+1)*(i<15)]+=c-1+37*(c-1)*(i==15);o[i]-=c*65536;}}
static void sel(gf p,gf q,int b){LL t,c=~((LL)b-1);int i;F(i,16){t=c&(p[i]^q[i]);p[i]^=t;q[i]^=t;}}
static void pack(u8*o,const gf n){int i,j,b;gf m,t;set(t,n);car(t);car(t);car(t);
 F(j,2){m[0]=t[0]-0xffed;for(i=1;i<15;i++){m[i]=t[i]-0xffff-((m[i-1]>>16)&1);m[i-1]&=0xffff;}
  m[15]=t[15]-0x7fff-((m[14]>>16)&1);b=(int)((m[15]>>16)&1);m[14]&=0xffff;sel(t,m,1-b);}
 F(i,16){o[2*i]=(u8)(t[i]&0xff);o[2*i+1]=(u8)(t[i]>>8);}}
static void unpack(gf o,const u8*n){int i;F(i,16)o[i]=n[2*i]+((LL)n[2*i+1]<<8);o[15]&=0x7fff;}
static void add_(gf o,const gf a,const gf b){int i;F(i,16)o[i]=a[i]+b[i];}
static void sub_(gf o,const gf a,const gf b){int i;F(i,16)o[i]=a[i]-b[i];}
/* Skladniki maja najwyzej ok. 2^18, wiec mnozenie 32x32 wystarcza. */
static void mul(gf o,const gf a,const gf b){LL t[31];int x[16],y[16],i,j;F(i,31)t[i]=0;F(i,16){x[i]=(int)a[i];y[i]=(int)b[i];}
 F(i,16)F(j,16)t[i+j]+=(LL)x[i]*y[j];
 F(i,15)t[i]+=38*t[i+16];
 F(i,16)o[i]=t[i];
 car(o);car(o);}
static void inv(gf o,const gf i_){gf c;int a;set(c,i_);for(a=253;a>=0;a--){mul(c,c,c);if(a!=2&&a!=4)mul(c,c,i_);}set(o,c);}
static void pow2523(gf o,const gf i_){gf c;int a;set(c,i_);for(a=250;a>=0;a--){mul(c,c,c);if(a!=1)mul(c,c,i_);}set(o,c);}
static int diff(const u8*a,const u8*b,int n){unsigned d=0;int i;F(i,n)d|=a[i]^b[i];return d!=0;}
void cp_x25519(u8*q,const u8*n,const u8*p){
 u8 z[32];gf x,a,b,c,d,e,f;int i,r;static const u8 nine[32]={9};if(!p)p=nine;
 F(i,32)z[i]=n[i];z[31]=(u8)((z[31]&127)|64);z[0]&=248;unpack(x,p);set(b,x);set(a,gf1);set(c,gf0);set(d,gf1);
 for(i=254;i>=0;--i){r=(z[i>>3]>>(i&7))&1;sel(a,b,r);sel(c,d,r);
  add_(e,a,c);sub_(a,a,c);add_(c,b,d);sub_(b,b,d);mul(d,e,e);mul(f,a,a);mul(a,c,a);mul(c,b,e);
  add_(e,a,c);sub_(a,a,c);mul(b,a,a);sub_(c,d,f);mul(a,c,k121665);add_(a,a,d);mul(c,c,a);mul(a,d,f);mul(d,b,x);mul(b,e,e);
  sel(a,b,r);sel(c,d,r);}
 inv(c,c);mul(a,a,c);pack(q,a);
}
static void add(gf p[4],gf q[4]){gf a,b,c,d,t,e,f,g,h;
 sub_(a,p[1],p[0]);sub_(t,q[1],q[0]);mul(a,a,t);add_(b,p[0],p[1]);add_(t,q[0],q[1]);mul(b,b,t);mul(c,p[3],q[3]);mul(c,c,D2);mul(d,p[2],q[2]);add_(d,d,d);
 sub_(e,b,a);sub_(f,d,c);add_(g,d,c);add_(h,b,a);mul(p[0],e,f);mul(p[1],h,g);mul(p[2],g,f);mul(p[3],e,h);}
static void swap(gf p[4],gf q[4],int b){int i;F(i,4)sel(p[i],q[i],b);}
static int par(const gf a){u8 d[32];pack(d,a);return d[0]&1;}
static void ppack(u8*r,gf p[4]){gf tx,ty,zi;inv(zi,p[2]);mul(tx,p[0],zi);mul(ty,p[1],zi);pack(r,ty);r[31]^=(u8)(par(tx)<<7);}
static void smul(gf p[4],gf q[4],const u8*s){int i;set(p[0],gf0);set(p[1],gf1);set(p[2],gf1);set(p[3],gf0);
 for(i=255;i>=0;--i){int b=(s[i/8]>>(i&7))&1;swap(p,q,b);add(q,p);add(p,p);swap(p,q,b);}}
static void sbase(gf p[4],const u8*s){gf q[4];set(q[0],X);set(q[1],Y);set(q[2],gf1);mul(q[3],X,Y);smul(p,q,s);}
static void modL(u8*r,LL x[64]){LL c;int i,j;
 for(i=63;i>=32;--i){c=0;for(j=i-32;j<i-12;++j){x[j]+=c-16*x[i]*L[j-(i-32)];c=(x[j]+128)>>8;x[j]-=c*256;}x[j]+=c;x[i]=0;}
 c=0;F(j,32){x[j]+=c-(x[31]>>4)*L[j];c=x[j]>>8;x[j]&=255;}
 F(j,32)x[j]-=c*L[j];
 F(i,32){x[i+1]+=x[i]>>8;r[i]=(u8)(x[i]&255);}}
static void reduce(u8*r){LL x[64];int i;F(i,64)x[i]=r[i];F(i,64)r[i]=0;modL(r,x);}
void cp_sha512(u8*o,const void*a,unsigned na,const void*b,unsigned nb,const void*c,unsigned nc){
 mbedtls_sha512_context h;mbedtls_sha512_init(&h);mbedtls_sha512_starts(&h,0);if(na)mbedtls_sha512_update(&h,a,na);if(nb)mbedtls_sha512_update(&h,b,nb);if(nc)mbedtls_sha512_update(&h,c,nc);mbedtls_sha512_finish(&h,o);mbedtls_sha512_free(&h);}
static void expand(u8*d,const u8*seed){cp_sha512(d,seed,32,0,0,0,0);d[0]&=248;d[31]&=127;d[31]|=64;}
void cp_ed_public(u8*pk,const u8*seed){u8 d[64];gf p[4];expand(d,seed);sbase(p,d);ppack(pk,p);}
void cp_ed_sign(u8*sig,const u8*m,unsigned n,const u8*seed,const u8*pk){
 u8 d[64],r[64],h[64],rk[64];LL x[64];gf p[4];int i,j;
 expand(d,seed);cp_sha512(r,d+32,32,m,n,0,0);reduce(r);sbase(p,r);ppack(sig,p);
 memcpy(rk,sig,32);memcpy(rk+32,pk,32);cp_sha512(h,rk,64,m,n,0,0);reduce(h);
 F(i,64)x[i]=0;F(i,32)x[i]=r[i];F(i,32)F(j,32)x[i+j]+=h[i]*(LL)d[j];modL(sig+32,x);
}
static int unneg(gf r[4],const u8*p){gf t,chk,num,den,den2,den4,den6;u8 a[32],b[32];
 set(r[2],gf1);unpack(r[1],p);mul(num,r[1],r[1]);mul(den,num,D);sub_(num,num,r[2]);add_(den,r[2],den);
 mul(den2,den,den);mul(den4,den2,den2);mul(den6,den4,den2);mul(t,den6,num);mul(t,t,den);pow2523(t,t);mul(t,t,num);mul(t,t,den);mul(t,t,den);mul(r[0],t,den);
 mul(chk,r[0],r[0]);mul(chk,chk,den);pack(a,chk);pack(b,num);if(diff(a,b,32))mul(r[0],r[0],I);
 mul(chk,r[0],r[0]);mul(chk,chk,den);pack(a,chk);if(diff(a,b,32))return -1;
 if(par(r[0])==(p[31]>>7))sub_(r[0],gf0,r[0]);
 mul(r[3],r[0],r[1]);return 0;}
int cp_ed_check(const u8*sig,const u8*m,unsigned n,const u8*pk){
 u8 h[64],t[32],rk[64];gf p[4],q[4];int i;if(unneg(q,pk))return -1;
 for(i=31;i>=0&&sig[32+i]==L[i];i--){}
 if(i<0||sig[32+i]>L[i])return -1;                         /* S >= L */
 memcpy(rk,sig,32);memcpy(rk+32,pk,32);cp_sha512(h,rk,64,m,n,0,0);reduce(h);smul(p,q,h);sbase(q,sig+32);add(p,q);ppack(t,p);return diff(sig,t,32)?-1:0;
}
