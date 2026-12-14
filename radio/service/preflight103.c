#include "preflight77.h"
#include "n49_match.h"
static int rd(const N51_Input*i,uint32_t a,void*out,uint32_t n){return a>=0xc0000000u && a<0xeffff000u && n<=128 && n<=0xeffff000u-a && i->read(i->ctx,a,out,n)==1;}
static uint8_t p77_config[N49_CONFIG_MAX];   /* v23: under the model gate, like the rest of this file */
static int ptr(uint32_t p){return p>=0xc0000000u&&p<0xefffe000u&&!(p&3);}
static int eq(const void*a,const void*b,uint32_t n){const uint8_t*x=a,*y=b;while(n--)if(*x++!=*y++)return 0;return 1;}
static uint32_t one(const N51_Input*i,const N50*s,P77_Report*r){
 N50_View v;N39_READER nr={i->ctx,i->read};N39_SNAPSHOT ep;uint32_t node[10],iv[12],q[2],ifp,parent[17],pi[12],hub[17],hi[12],hc[17],reg[2];
 uint8_t d[18],f[9],m[2],*c=p77_config;uint32_t total,k,n;
 if(!N51_View(i,&v)||v.nodes!=1||v.node!=s->node)return P77_REGISTRY;
 if(!ptr(v.node)||!rd(i,v.node,node,sizeof(node))||node[0]!=i->registration||node[6]!=1||!ptr(node[9])||!rd(i,node[9],iv,sizeof(iv))||iv[0]!=2||iv[1]!=1||iv[2]>15||!ptr(iv[6])||!ptr(iv[7]))return P77_NODE;
 /* Recheck direct EHCI topology; child is bound, unlike N55 pre-attach. */
 if(!ptr(node[4])||!rd(i,node[4],parent,sizeof(parent))||parent[6]!=1||!ptr(parent[9])||!rd(i,parent[9],pi,sizeof(pi))||pi[0]!=2||pi[1]!=1||pi[2]!=0xffffffffu||pi[3]!=iv[3]||pi[4]!=iv[4]||pi[6]!=iv[6]||!pi[8]||pi[8]>16||pi[10]!=node[4]||iv[10]!=node[4])return P77_NODE;
 if(!ptr(parent[4])||!rd(i,parent[4],hub,sizeof(hub))||hub[6]!=1||!ptr(hub[9])||!rd(i,hub[9],hi,sizeof(hi))||hi[3]!=6||hi[4]!=12||hi[0]!=0||hi[10]!=hub[4]||!ptr(hub[0])||!rd(i,hub[0],reg,8)||reg[0]!=0xc09807acu||reg[1]!=1)return P77_NODE;
 if(!ptr(hub[4])||!rd(i,hub[4],hc,sizeof(hc))||hc[4]||!ptr(hc[0])||!rd(i,hc[0],reg,8)||reg[0]!=0xc09807d4u||reg[1]!=0)return P77_NODE;
 if(!N39_Capture(&nr,iv[6],&ep)||ep.kind!=N39_EHCI_TABLE_MATCH||ep.packet!=64||ep.refs!=1||ep.bus!=hc[8]||!ptr(ep.bus)||!ptr(ep.pipe))return P77_EP0;
 if(!rd(i,ep.usb+0x40,d,18)||!rd(i,ep.usb+0x54,&r->config,4)||!ptr(r->config)||!rd(i,r->config,c,9))return P77_PROFILE;
 total=c[2]|((uint32_t)c[3]<<8);if(total<32||total>N49_CONFIG_MAX||c[4]!=pi[8])return P77_PROFILE;
 for(k=0;k<total;k+=n){n=total-k;if(n>128)n=128;if(!rd(i,r->config+k,c+k,n))return P77_PROFILE;}
 if(!rd(i,iv[7]+8,&ifp,4)||ifp<r->config+9||ifp-r->config>total-9||!rd(i,ifp,f,9)||f[2]!=iv[2]||!N49_Match(d,18,c,total,f,9,1,1,1,64,1,0))return P77_PROFILE;
 r->generation=s->generation;r->node=v.node;r->usb=ep.usb;r->bus=ep.bus;r->pipe=ep.pipe;r->iface=ifp;
 if(!rd(i,ep.pipe+0x14,q,8)||!rd(i,ep.bus+0x6d8,m,2))return P77_READ;
 r->queue_head=q[0];r->queue_tail=q[1];r->polling=m[0];r->dead=m[1];
 if(r->queue_head||r->queue_tail!=ep.pipe+0x14)return P77_QUEUE;
 if(r->dead)return P77_DEAD;
 if(r->polling)return P77_POLLING;
 /* Native 338C0/33990 use context+4 = bus and context+20 = suspend state.
    Deferred 38A9C takes its context from bus+4. No MMIO or native calls. */
 if(!rd(i,ep.bus+4,&r->power_context,4)||!rd(i,ep.bus+0x6dc,&r->bus_suspended,4))return P77_READ;
 if(!ptr(r->power_context))return P77_POWER_CONTEXT;
 if(!rd(i,r->power_context+4,&r->power_bus,4)||!rd(i,r->power_context+0x20,&r->power_state,4))return P77_READ;
 if(r->power_bus!=ep.bus)return P77_POWER_CONTEXT;
 if(r->bus_suspended||r->power_state)return P77_SUSPENDED;
 return P77_OK;
}
uint32_t P77_Check(const N51_Input*i,const N50*s,uint32_t verified,uint32_t gen,P77_Report*out){
 P77_Report a,b;uint32_t rc,k;volatile uint8_t *pa=(volatile uint8_t*)&a,*pb=(volatile uint8_t*)&b;
 for(k=0;k<sizeof(a);k++){pa[k]=0;pb[k]=0;}
 if(!out)return P77_CONTEXT;
 *out=a;
 if(!i||!i->read||!s||verified!=1||i->active_callbacks)return P77_CONTEXT;
 if(s->phase!=N50_BOUND||s->accepting!=1||!gen||s->generation!=gen||!s->node||s->attaches!=gen||s->detaches!=gen-1)return P77_LIFECYCLE;
 rc=one(i,s,&a);if(rc!=P77_OK){*out=a;return rc;}
 rc=one(i,s,&b);if(rc!=P77_OK||!eq(&a,&b,sizeof(a))||s->phase!=N50_BOUND||s->generation!=gen||s->node!=a.node||s->accepting!=1||s->attaches!=gen||s->detaches!=gen-1)return P77_CHANGED;
 *out=b;return P77_OK;
}
