#ifndef PREFLIGHT77_H
#define PREFLIGHT77_H
#include "n51_view.h"
#include "n39_snapshot.h"
/* Read-only diagnostic. Caller supplies a valid serialized native read context.
 * Passing does NOT authorize submit, retain a native pointer, or imply lease.
 * No write, no native call, no transfer. Output contains copies only. */
enum {P77_OK=1,P77_CONTEXT,P77_LIFECYCLE,P77_REGISTRY,P77_NODE,P77_EP0,P77_PROFILE,P77_QUEUE,P77_POLLING,P77_DEAD,P77_CHANGED,P77_READ,P77_POWER_CONTEXT,P77_SUSPENDED};
typedef struct {uint32_t generation,node,usb,bus,pipe,config,iface,polling,dead,queue_head,queue_tail,power_context,power_bus,power_state,bus_suspended;} P77_Report;
uint32_t P77_Check(const N51_Input*,const N50*,uint32_t verified,uint32_t expected_generation,P77_Report*);
#endif
