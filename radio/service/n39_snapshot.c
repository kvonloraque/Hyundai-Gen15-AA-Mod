#include "n39_snapshot.h"
static uint32_t ptr(uint32_t p){return p>=0xc0000000U&&p<0xeffff000U&&!(p&3U);}
static uint32_t n39_rd(const N39_READER*r,uint32_t a,void*out,uint32_t n){return ptr(a)&&n<=128U&&r->read(r->ctx,a,out,n);}
static uint32_t same(const void*a,const void*b,uint32_t n){const uint8_t*x=a,*y=b;while(n--)if(*x++!=*y++)return 0;return 1;}
static uint32_t one(const N39_READER*r,uint32_t usb,N39_SNAPSHOT*s){
 uint32_t u[3],p[12],ep[2],bus[3];uint8_t dev[18],desc[8];
 static const uint32_t eb[8]={0xc09772a0U,0xc09747c0U,0xc09747f4U,0xc0974810U,0xc09748a0U,0xc09748c0U,0xc0974530U,0xc0977020U};
 static const uint32_t epm[5]={0,0xc09789b8U,0xc0978da0U,0xc0977accU,0xc09748e0U};
 if(!n39_rd(r,usb,u,sizeof(u))||!n39_rd(r,usb+0x40,dev,sizeof(dev))||dev[0]!=18||dev[1]!=1)return 0;
 if(!n39_rd(r,u[1],p,sizeof(p))||p[0]||p[1]!=usb||!n39_rd(r,p[2],ep,sizeof(ep))||!ep[1]||!n39_rd(r,ep[0],desc,sizeof(desc)))return 0;
 if(desc[0]!=7||desc[1]!=5||desc[2]||desc[3]||desc[5]||!(desc[4]==8||desc[4]==16||desc[4]==32||desc[4]==64)||dev[7]!=desc[4])return 0;
 if(!n39_rd(r,u[0],bus,sizeof(bus))||!n39_rd(r,bus[2],s->bm,sizeof(s->bm))||!n39_rd(r,p[11],s->pm,sizeof(s->pm)))return 0;
 /* Only the exact previously audited EHCI tables qualify. Unknown stays
  * unknown (including possible OHCI); no selection by one function address. */
 s->kind=same(s->bm,eb,sizeof(eb))&&same(s->pm,epm,sizeof(epm))?N39_EHCI_TABLE_MATCH:N39_UNKNOWN;
 s->usb=usb;s->bus=u[0];s->pipe=u[1];s->endpoint=p[2];s->descriptor=ep[0];s->packet=desc[4];s->refs=ep[1];s->bus_table=bus[2];s->pipe_table=p[11];
 /* Clear no native memory. s is our own snapshot. */
 return 1;
}
uint32_t N39_Capture(const N39_READER*r,uint32_t usb,N39_SNAPSHOT*out){
 N39_SNAPSHOT a,b;uint32_t i;uint8_t*dst=(uint8_t*)out;const uint8_t*src=(const uint8_t*)&a;
 if(!r||!r->read||!out||!ptr(usb)||!one(r,usb,&a)||!one(r,usb,&b)||!same(&a,&b,sizeof(a)))return 0;
 for(i=0;i<sizeof(a);i++)dst[i]=src[i];return 1;
}
