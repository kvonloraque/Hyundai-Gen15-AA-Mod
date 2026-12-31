/* Brakujace funkcje C dla FFmpeg w Windows CE (z VideoLab04, sprawdzonego w radiu). */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <limits.h>
extern void text(const char*);

extern void fatal(const char*) __attribute__((noreturn));
extern unsigned GetTickCount(void);
extern int _vsnprintf(char*,size_t,const char*,va_list);
extern int sscanf(const char*,const char*,...);
extern double sqrt(double),floor(double),ceil(double),pow(double,double),sin(double),fabs(double);
static int error_number;
int *__errno_location(void){return &error_number;}
void abort(void){fatal("abort called by FFmpeg");}
/* No environment variables in the benchmark. */
char *getenv(const char*s){(void)s;return 0;}
/* Optional paths are intentionally unavailable. Fail clearly if invoked. */
#define UNSUPPORTED(n) fatal("unsupported CRT: " n)
int open(const char*s,int flags,...){(void)s;(void)flags;UNSUPPORTED("open");}
int close(int f){(void)f;UNSUPPORTED("close");}
long read(int f,void*b,unsigned n){(void)f;(void)b;(void)n;UNSUPPORTED("read");}
long time(long*p){(void)p;UNSUPPORTED("time");}
void *gmtime_r(const void*t,void*b){(void)t;(void)b;UNSUPPORTED("gmtime_r");}
void *localtime_r(const void*t,void*b){(void)t;(void)b;UNSUPPORTED("localtime_r");}
long mktime(void*t){(void)t;UNSUPPORTED("mktime");}
long clock(void){/* Only used by optional random seed path; not used for benchmark timing. */UNSUPPORTED("clock");}
void *stderr=0;
int fprintf(void*f,const char*s,...){(void)f;(void)s;UNSUPPORTED("fprintf");}
int fputs(const char*s,void*f){(void)f;(void)s;UNSUPPORTED("fputs");}
extern void *malloc(size_t),*realloc(void*,size_t);extern void free(void*);
int vsnprintf(char*out,size_t n,const char*fmt,va_list args){
    /* Old Microsoft _vsnprintf returns -1 on truncation. Recompute length in a
     * bounded scratch buffer with copied va_list; fail closed above 1 MiB. */
    int r;va_list cp;char *tmp;size_t cap;
    if(n){va_copy(cp,args);r=_vsnprintf(out,n,fmt,cp);va_end(cp);if(r>=0&&(size_t)r<n)return r;out[n-1]=0;if(r>=0)return r;}
    for(cap=256;cap<=1048576;cap*=2){tmp=malloc(cap);if(!tmp)fatal("format allocation failed");va_copy(cp,args);r=_vsnprintf(tmp,cap,fmt,cp);va_end(cp);if(r>=0&&(size_t)r<cap){if(n){size_t i,k=(size_t)r<n-1?(size_t)r:n-1;for(i=0;i<k;i++)out[i]=tmp[i];out[k]=0;}free(tmp);return r;}free(tmp);}
    fatal("unsupported or oversized CRT format");
}
int snprintf(char*out,size_t n,const char*fmt,...){int r;va_list ap;va_start(ap,fmt);r=vsnprintf(out,n,fmt,ap);va_end(ap);return r;}
/* Integer-only 64-bit division; avoid an unverified CE arithmetic helper ABI. */
static uint64_t divmod(uint64_t a,uint64_t b,uint64_t *rem){uint64_t q=0,r=0;unsigned i;if(!b)fatal("integer division by zero");for(i=64;i>0;i--){uint64_t high=r>>63;r=(r<<1)|((a>>(i-1))&1u);if(high||r>=b){r-=b;q|=UINT64_C(1)<<(i-1);}}if(rem)*rem=r;return q;}
uint64_t __udivdi3(uint64_t a,uint64_t b){return divmod(a,b,0);}
static uint64_t mag(int64_t a){return a<0?0-(uint64_t)a:(uint64_t)a;}
int64_t __divdi3(int64_t a,int64_t b){uint64_t q=divmod(mag(a),mag(b),0);return (int64_t)((a<0)!=(b<0)?0-q:q);}
int64_t __moddi3(int64_t a,int64_t b){uint64_t r;divmod(mag(a),mag(b),&r);return (int64_t)(a<0?0-r:r);}
/* Porownania double wylacznie na liczbach calkowitych (soft-float podaje je w tych samych rejestrach). Z typem double clang robil z nich wywolanie samych siebie. */
typedef union {double d;uint64_t u;} DB;
#define M63 UINT64_C(0x7fffffffffffffff)
#define NANB(u) (((u)&M63)>UINT64_C(0x7ff0000000000000))
static int cmp(uint64_t a,uint64_t b,int unordered){if(NANB(a)||NANB(b))return unordered;if(a==b||(!(a&M63)&&!(b&M63)))return 0;if((a>>63)!=(b>>63))return a>>63?-1:1;return ((a<b)^(int)(a>>63))?-1:1;}
int __eqdf2(uint64_t a,uint64_t b){return cmp(a,b,1);}
int __nedf2(uint64_t a,uint64_t b){return cmp(a,b,1);}
int __ledf2(uint64_t a,uint64_t b){return cmp(a,b,1);}
int __ltdf2(uint64_t a,uint64_t b){return cmp(a,b,1);}
int __gedf2(uint64_t a,uint64_t b){return cmp(a,b,-1);}
int __gtdf2(uint64_t a,uint64_t b){return cmp(a,b,-1);}
int __unorddf2(uint64_t a,uint64_t b){return NANB(a)||NANB(b);}
double trunc(double a){DB x={.d=a};int e=(int)((x.u>>52)&2047)-1023;if(e<0)x.u&=UINT64_C(0x8000000000000000);else if(e<52)x.u&=~((UINT64_C(1)<<(52-e))-1);return x.d;}
long long llrint(double a){/* nearest-even, default rounding mode only */
    double f;long long i;if(a!=a||a>=9223372036854775808.0||a<-9223372036854775808.0)return LLONG_MIN;
    f=trunc(a);i=(long long)f;double d=a-f;if(d>0.5||(d==0.5&&(i&1)))i++;if(d<-0.5||(d==-0.5&&(i&1)))i--;return i;
}
static int dig(unsigned char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='z')return c-'a'+10;if(c>='A'&&c<='Z')return c-'A'+10;return 99;}
long long strtoll(const char*s,char**end,int base){const char *p=s,*first;uint64_t v=0,lim;int negative=0,overflow=0,k;if(base&& (base<2||base>36)){error_number=22;if(end)*end=(char*)s;return 0;}while(*p==' '||(*p>='\t'&&*p<='\r'))p++;if(*p=='-'||*p=='+')negative=*p++=='-';if((base==0||base==16)&&p[0]=='0'&&(p[1]=='x'||p[1]=='X')&&dig(p[2])<16){p+=2;base=16;}if(!base)base=*p=='0'?8:10;first=p;lim=negative?UINT64_C(0x8000000000000000):UINT64_C(0x7fffffffffffffff);while((k=dig(*p))<base){if(v>(lim-(unsigned)k)/(unsigned)base)overflow=1;else if(!overflow)v=v*(unsigned)base+(unsigned)k;p++;}if(end)*end=(char*)(p==first?s:p);if(overflow){error_number=34;return negative?LLONG_MIN:LLONG_MAX;}return (long long)(negative?0-v:v);}
int __nesf2(float a,float b){union{float f;uint32_t u;}x={.f=a},y={.f=b};uint32_t m=0x7fffffffu;if((x.u&m)>0x7f800000u||(y.u&m)>0x7f800000u)return 1;return x.u!=y.u&&((x.u&m)||(y.u&m));}

/* FFmpeg zeruje i kopiuje male kawalki ok. 8 tys. razy na klatke; wlasna wersja nie wychodzi do coredll, wiec nie wypycha dekodera z pamieci podrecznej. */
void*memset(void*p,int v,size_t n){unsigned char*d=p;uint32_t w=(unsigned char)v*0x01010101u;while(n&&((uintptr_t)d&3)){*d++=(unsigned char)v;n--;}
 for(;n>=16;n-=16,d+=16){((uint32_t*)d)[0]=w;((uint32_t*)d)[1]=w;((uint32_t*)d)[2]=w;((uint32_t*)d)[3]=w;}
 for(;n>=4;n-=4,d+=4)*(uint32_t*)d=w;
 while(n--)*d++=(unsigned char)v;
 return p;}
typedef struct {uint32_t v;} __attribute__((packed)) U32;
void*memcpy(void*restrict p,const void*restrict q,size_t n){unsigned char*d=p;const unsigned char*s=q;while(n&&((uintptr_t)d&3)){*d++=*s++;n--;}
 if((uintptr_t)s&3)for(;n>=4;n-=4,d+=4,s+=4)*(uint32_t*)d=((const U32*)s)->v;
 else{for(;n>=16;n-=16,d+=16,s+=16){uint32_t a=((const uint32_t*)s)[0],b=((const uint32_t*)s)[1],c=((const uint32_t*)s)[2],e=((const uint32_t*)s)[3];((uint32_t*)d)[0]=a;((uint32_t*)d)[1]=b;((uint32_t*)d)[2]=c;((uint32_t*)d)[3]=e;}
  for(;n>=4;n-=4,d+=4,s+=4)*(uint32_t*)d=*(const uint32_t*)s;}
 while(n--)*d++=*s++;
 return p;}
