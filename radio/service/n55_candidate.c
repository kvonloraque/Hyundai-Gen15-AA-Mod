#include "n55_candidate.h"
#include "n49_match.h"
#include <stddef.h>
typedef struct {
 uint32_t child[17],ci[12],parent[17],pi[12],hub[17],hi[12],hc[17];
 uint32_t hubreg[2],hcreg[2],cfg,ifdesc,total;
 N39_SNAPSHOT ep;
 uint8_t dev[18],config[N49_CONFIG_MAX],iface[9];
} Snapshot;
/* v23: static (the configuration of any phone may be long, the native callback stack is not ours).
 * All callers run under the one model gate. */
static Snapshot n55_first,n55_again;
static uint32_t n55_read(const N39_READER*r,uint32_t a,void*out,uint32_t n){
 return a>=0xc0000000u && a<0xeffff000u && !(a&3u) && n<=4096 && r->read(r->ctx,a,out,n)==1;
}
static uint32_t equal55(const void*a,const void*b,uint32_t n){const uint8_t*x=a,*y=b;while(n--)if(*x++!=*y++)return 0;return 1;}
static uint32_t snapshot55(const N39_READER*r,uint32_t node,Snapshot*t,N55_DIAG*d){
 uint32_t usb,i,off;uint8_t header[9];
 d->reason=2;
 if(!n55_read(r,node,t->child,sizeof(t->child))||t->child[0]||t->child[6]!=1||
    !n55_read(r,t->child[9],t->ci,sizeof(t->ci)))return 0;
 usb=t->ci[6];d->vid=t->ci[3];d->pid=t->ci[4];d->ifnum=t->ci[2];d->reason=3;
 if(t->ci[0]!=2||t->ci[1]!=1||t->ci[2]>15||t->ci[10]!=t->child[4])return 0;
 /* Composite attach has already set config/count and self-reference
  * in parent ivars; the earlier root probe had different values. */
 d->reason=16;
 if(!n55_read(r,t->child[4],t->parent,sizeof(t->parent)))return 0;
 d->reason=17;if(t->parent[6]!=1)return 0;
 d->reason=18;if(!n55_read(r,t->parent[9],t->pi,sizeof(t->pi)))return 0;
 d->reason=19;if(t->pi[6]!=usb)return 0;
 d->reason=20;if(t->pi[0]!=2)return 0;
 d->reason=21;if(t->pi[1]!=t->ci[1])return 0;
 d->reason=22;if(t->pi[2]!=0xffffffffu)return 0;
 d->reason=23;if(t->pi[3]!=t->ci[3]||t->pi[4]!=t->ci[4])return 0;
 d->reason=24;if(t->pi[10]!=t->child[4])return 0;
 d->reason=25;if(!t->pi[8]||t->pi[8]>16)return 0;
 d->reason=5;
 if(!n55_read(r,t->parent[4],t->hub,sizeof(t->hub))||t->hub[6]!=1||
    !n55_read(r,t->hub[9],t->hi,sizeof(t->hi))||t->hi[3]!=6||t->hi[4]!=12||t->hi[0]!=0||t->hi[10]!=t->hub[4]||
    !n55_read(r,t->hub[0],t->hubreg,sizeof(t->hubreg))||t->hubreg[0]!=0xc09807acu||t->hubreg[1]!=1)return 0;
 d->reason=6;
 if(!n55_read(r,t->hub[4],t->hc,sizeof(t->hc))||t->hc[4]||
    !n55_read(r,t->hc[0],t->hcreg,sizeof(t->hcreg))||t->hcreg[0]!=0xc09807d4u||t->hcreg[1]!=0)return 0;
 d->reason=7;
 if(usb<0xc0000000u||usb>=0xeffff000u||(usb&3u))return 0;
 if(!n55_read(r,usb+0x40,t->dev,18))return 0;
 for(i=0;i<18;i++)d->dev[i]=t->dev[i];d->flags|=1;
 if(!n55_read(r,usb+0x54,&t->cfg,4))return 0;
 d->cfg=t->cfg;
 if(!n55_read(r,t->cfg,header,9)||header[0]!=9||header[1]!=2)return 0;
 t->total=header[2]|((uint32_t)header[3]<<8);
 if(t->total<32||t->total>N49_CONFIG_MAX||header[4]!=t->pi[8])return 0;
 for(i=0;i<N49_CONFIG_MAX;i++)t->config[i]=0;
 if(!n55_read(r,t->cfg,t->config,t->total)||!equal55(header,t->config,9))return 0;
 for(i=0;i<62;i++)d->config[i]=t->config[i];d->flags|=2;   /* the report keeps the first 62 bytes */
 d->reason=8;
 if(t->ci[7]<0xc0000000u||t->ci[7]>=0xeffff000u||(t->ci[7]&3u)||
    !n55_read(r,t->ci[7]+8,&t->ifdesc,4))return 0;
 d->ifdesc=t->ifdesc;
 off=t->ifdesc-t->cfg;if(t->ifdesc<t->cfg+9u||off>t->total-9u)return 0;
 d->reason=9;
 if(r->read(r->ctx,t->ifdesc,t->iface,9)!=1)return 0;
 for(i=0;i<9;i++)d->iface[i]=t->iface[i];d->flags|=4;
 if(!equal55(t->iface,t->config+off,9)||t->iface[2]!=t->ci[2])return 0;
 d->reason=10;
 if(!N39_Capture(r,usb,&t->ep)||t->ep.bus!=t->hc[8])return 0;
 return 1;
}
static void clear55(N55_DIAG*d,uint32_t node){uint32_t i;uint8_t*p=(uint8_t*)d;for(i=0;i<sizeof(*d);i++)p[i]=0;d->node=node;d->ifnum=0xffffffffu;d->reason=1;}
static uint32_t ready55(const N39_READER*r,uint32_t node,uint32_t verified,const N50*s,Snapshot*out,N55_DIAG*d){
 N55_DIAG second;
 clear55(d,node);
 if(!r||!r->read||verified!=1||!s||s->accepting!=1||s->phase!=N50_IDLE)return 0;
 if(!snapshot55(r,node,out,d))return 0;
 clear55(&second,node);
 d->reason=11;
 if(!snapshot55(r,node,&n55_again,&second)||!equal55(out,&n55_again,offsetof(Snapshot,iface)+9))return 0;
 d->reason=12;
 if(!N49_Match(out->dev,18,out->config,out->total,out->iface,9,verified,1,out->ep.kind==N39_EHCI_TABLE_MATCH,out->ep.packet,1,0))return 0;
 d->reason=14;return 1;
}
uint32_t N55_MatchNodeDiag(const N39_READER*r,uint32_t node,uint32_t verified,const N50*s,N55_DIAG*d){return ready55(r,node,verified,s,&n55_first,d);}
uint32_t N55_AttachNodeDiag(const N39_READER*r,uint32_t node,uint32_t verified,N50*s,N55_DIAG*d){
 const Snapshot*snap=&n55_first;
 if(!ready55(r,node,verified,s,&n55_first,d))return 0;
 if(!N50_Attach(s,node,snap->dev,18,snap->config,snap->total,snap->iface,9,verified,1,snap->ep.kind==N39_EHCI_TABLE_MATCH,snap->ep.packet)){d->reason=13;return 0;}
 return 1;
}
uint32_t N55_MatchNode(const N39_READER*r,uint32_t node,uint32_t verified,const N50*s){N55_DIAG d;return N55_MatchNodeDiag(r,node,verified,s,&d);}
uint32_t N55_AttachNode(const N39_READER*r,uint32_t node,uint32_t verified,N50*s){N55_DIAG d;return N55_AttachNodeDiag(r,node,verified,s,&d);}
