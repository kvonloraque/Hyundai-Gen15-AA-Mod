#ifndef N50_LIFECYCLE_H
#define N50_LIFECYCLE_H
#include <stdint.h>
/* Offline lifecycle core. ALL entry points require external serialization.
 * IDs are opaque snapshot tokens, never dereferenced. No USB I/O or native API.
 * Fresh state may only be initialized before registration, not to clear a fault. */
enum {N50_IDLE, N50_PENDING, N50_BOUND, N50_DRAINING, N50_FAULT};
typedef struct {uint32_t phase, accepting, generation, node, attaches, detaches;} N50;
typedef struct {uint32_t coherent, registration_owned, nodes, active_callbacks, node;} N50_View;
void N50_Init(N50 *s);
uint32_t N50_Attach(N50 *s,uint32_t node,const uint8_t *d,uint32_t nd,const uint8_t *c,uint32_t nc,const uint8_t *i,uint32_t ni,uint32_t fw,uint32_t root,uint32_t ehci,uint32_t packet);
uint32_t N50_Observe(N50 *s,const N50_View *v);
uint32_t N50_Detach(N50 *s,uint32_t node);
void N50_StopAccepting(N50 *s);
uint32_t N50_CanUnregister(const N50 *s,const N50_View *v);
#endif
