#include "n50_lifecycle.h"
#include "n49_match.h"
void N50_Init(N50*s){s->phase=N50_IDLE;s->accepting=1;s->generation=0;s->node=0;s->attaches=0;s->detaches=0;}
static uint32_t fault(N50*s){s->phase=N50_FAULT;s->accepting=0;return 0;}
uint32_t N50_Attach(N50*s,uint32_t node,const uint8_t*d,uint32_t nd,const uint8_t*c,uint32_t nc,const uint8_t*i,uint32_t ni,uint32_t fw,uint32_t root,uint32_t ehci,uint32_t packet){
 if(!s->accepting||s->phase!=N50_IDLE||!node)return 0;
 if(!N49_Match(d,nd,c,nc,i,ni,fw,root,ehci,packet,1,0))return 0;
 if(s->generation==UINT32_MAX)return fault(s);
 ++s->generation;++s->attaches;s->node=node;s->phase=N50_PENDING;return 1;
}
uint32_t N50_Detach(N50*s,uint32_t node){
 if((s->phase!=N50_PENDING&&s->phase!=N50_BOUND)||!node||node!=s->node)return fault(s);
 ++s->detaches;s->node=0;s->phase=N50_DRAINING;return 1;
}
/* Must be called under the proven native serialization boundary, after return
 * from native attach/detach. An incoherent view is not evidence of absence. */
uint32_t N50_Observe(N50*s,const N50_View*v){
 if(!v||v->coherent!=1||v->registration_owned!=1||v->active_callbacks||s->phase==N50_FAULT)return 0;
 if(v->nodes>1||(v->nodes==0&&v->node)||(v->nodes==1&&!v->node))return fault(s);
 switch(s->phase){
 case N50_PENDING: if(v->nodes!=1||v->node!=s->node)return fault(s);s->phase=N50_BOUND;return 1;
 case N50_BOUND: if(v->nodes!=1||v->node!=s->node)return fault(s);return 1;
 case N50_DRAINING: if(v->nodes)return 0;s->phase=N50_IDLE;return 1;
 case N50_IDLE: if(v->nodes)return fault(s);return 1;
 default:return fault(s);
 }
}
void N50_StopAccepting(N50*s){s->accepting=0;}
uint32_t N50_CanUnregister(const N50*s,const N50_View*v){
 return v&&s->phase==N50_IDLE&&!s->accepting&&!s->node&&s->attaches==s->detaches&&v->coherent==1&&v->registration_owned==1&&!v->nodes&&!v->node&&!v->active_callbacks;
}
