#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "mbedtls/platform_time.h"
#include "mbedtls/platform_util.h"
/* Host variant uses the OS via these test functions. Target uses only verified
 * COREDLL exports. No counter/timestamp entropy fallback exists. */
#ifdef HY_TLS_HOST
extern int HYHOST_Random(unsigned char*,unsigned int);
extern time_t HYHOST_Time(void);
extern unsigned int HYHOST_Tick(void);
int hy_os_random(unsigned char*p,unsigned int n){return HYHOST_Random(p,n);}
time_t hy_os_time(time_t*out){time_t t=HYHOST_Time();if(out)*out=t;return t;}
#define HY_TICK HYHOST_Tick
#else
typedef struct {unsigned short year,month,weekday,day,hour,minute,second,millisecond;} HY_SYSTEMTIME;
extern int CryptAcquireContextW(unsigned int*,const unsigned short*,const unsigned short*,unsigned int,unsigned int);
extern int CryptGenRandom(unsigned int,unsigned int,unsigned char*);
extern int CryptReleaseContext(unsigned int,unsigned int);
extern void GetSystemTime(HY_SYSTEMTIME*);
extern unsigned int GetTickCount(void);
int hy_os_random(unsigned char*p,unsigned int n){unsigned int h=0;int ok;if(!CryptAcquireContextW(&h,0,0,1,0xf0000000U))return 0;ok=CryptGenRandom(h,n,p);if(!CryptReleaseContext(h,0))ok=0;return ok;}
static int leap(unsigned y){return y%4==0&&(y%100!=0||y%400==0);}
time_t hy_os_time(time_t*out){
 HY_SYSTEMTIME s;unsigned int y,m,days=0;static const unsigned char md[12]={31,28,31,30,31,30,31,31,30,31,30,31};time_t t;
 GetSystemTime(&s);if(s.year<1970||s.year>2099||s.month<1||s.month>12||s.day<1||s.day>(unsigned)(md[s.month-1]+(s.month==2&&leap(s.year)))||s.hour>23||s.minute>59||s.second>59)t=(time_t)-1;
 else{for(y=1970;y<s.year;y++)days+=365+leap(y);for(m=1;m<s.month;m++)days+=md[m-1]+(m==2&&leap(s.year));days+=s.day-1;t=(time_t)(days*86400U+s.hour*3600U+s.minute*60U+s.second);}
 if(out)*out=t;return t;
}
#define HY_TICK GetTickCount
void*memcpy(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
void*memmove(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;if(a<b){size_t i;for(i=0;i<n;i++)a[i]=b[i];}else{while(n){n--;a[n]=b[n];}}return d;}
void*memset(void*p,int x,size_t n){unsigned char*a=p;while(n--)*a++=(unsigned char)x;return p;}
int memcmp(const void*a,const void*b,size_t n){const unsigned char*x=a,*y=b;while(n--){if(*x!=*y)return *x<*y?-1:1;x++;y++;}return 0;}
size_t strlen(const char*p){size_t n=0;while(p[n])n++;return n;}
int strcmp(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return (unsigned char)*a-(unsigned char)*b;}
int strncmp(const char*a,const char*b,size_t n){while(n){if(*a!=*b)return (unsigned char)*a-(unsigned char)*b;if(!*a)return 0;a++;b++;n--;}return 0;}
char*strchr(const char*p,int ch){for(;;p++){if((unsigned char)*p==(unsigned char)ch)return (char*)p;if(!*p)return 0;}}
char*strstr(const char*a,const char*b){size_t n=strlen(b);for(;;a++){if(!strncmp(a,b,n))return (char*)a;if(!*a)return 0;}}
#endif
_Noreturn void hy_tls_panic(int code){(void)code;__builtin_trap();}
mbedtls_ms_time_t mbedtls_ms_time(void){static unsigned int last;static unsigned long long high;unsigned int t=HY_TICK();if(t<last)high+=1ULL<<32;last=t;return (mbedtls_ms_time_t)(high|t);}
struct tm*mbedtls_platform_gmtime_r(const mbedtls_time_t*time,struct tm*out){
 unsigned long seconds,days,y=1970,m=0,original;static const unsigned char md[12]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(!time||!out||*time<0||((unsigned long long)*time)>4294967295ULL)return 0;
 seconds=(unsigned long)*time;memset(out,0,sizeof(*out));out->tm_sec=seconds%60;seconds/=60;out->tm_min=seconds%60;seconds/=60;out->tm_hour=seconds%24;days=seconds/24;out->tm_wday=(days+4)%7;
 for(;;){unsigned n=365+(y%4==0&&(y%100!=0||y%400==0));if(days<n)break;days-=n;y++;}
 original=days;for(;;){unsigned n=md[m]+(m==1&&y%4==0&&(y%100!=0||y%400==0));if(days<n)break;days-=n;m++;}
 out->tm_year=(int)y-1900;out->tm_mon=(int)m;out->tm_mday=(int)days+1;out->tm_yday=(int)original;return out;
}
#ifndef HY_TLS_HOST
int DllMain(void*h,unsigned int reason,void*p){(void)h;(void)reason;(void)p;return 1;}
#endif
#ifndef HY_TLS_HOST
/* Integer runtime needed by the selected Mbed TLS bigint code on MIPSII.
   No division operator here, so this cannot recursively call its own helper. */
unsigned long long __udivdi3(unsigned long long n,unsigned long long d){
 unsigned long long q=0,r=0;unsigned i;
 if(!d)__builtin_trap();
 for(i=64;i;i--){unsigned carry=(unsigned)(r>>63);r=(r<<1)|((n>>(i-1))&1ULL);if(carry||r>=d){r-=d;q|=1ULL<<(i-1);}}
 return q;
}
#endif
