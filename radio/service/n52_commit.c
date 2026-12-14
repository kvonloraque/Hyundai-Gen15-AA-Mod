#include "n52_commit.h"
uint32_t N52_Observe(N50 *s,const N50_View *v){
 if(!s)return N52_FAULT;
 if(s->phase==N50_FAULT)return N52_FAULT;
 if(!v||v->coherent!=1||v->registration_owned!=1||v->active_callbacks)return N52_WAIT;
 if(s->phase==N50_PENDING&&!v->nodes&&!v->node)return N52_WAIT;
 if(N50_Observe(s,v))return N52_CONFIRMED;
 return s->phase==N50_FAULT?N52_FAULT:N52_WAIT;
}
