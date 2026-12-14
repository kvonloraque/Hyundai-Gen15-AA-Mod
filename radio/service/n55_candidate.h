#ifndef N55_CANDIDATE_H
#define N55_CANDIDATE_H
#include "n39_snapshot.h"
#include "n50_lifecycle.h"
/* Offline adapter. Caller must hold a proven native callback lifetime and
 * serialization boundary. Never calls native functions or acquires EP0. */
uint32_t N55_MatchNode(const N39_READER *r,uint32_t node,uint32_t verified,const N50 *s);
uint32_t N55_AttachNode(const N39_READER *r,uint32_t node,uint32_t verified,N50 *s);
/* Diagnostic-only copies, never dereferenced outside the callback. */
#define N55_REASON_COUNT 26
/* 0=no observation, 1=gate, 2=node, 3=identity, 4=parent, 5=hub,
 * 6=controller, 7=device/config, 8=interface pointer, 9=interface bytes,
 * 10=EP0, 11=inconsistent snapshots, 12=exact profile, 13=lifecycle,
 * 14=accepted, 15=revoked after match.
 * 16=parent read,17=parent flag,18=parent ivars read,19=USB object,
 * 20=type,21=config,22=interface index,23=VID/PID,24=self,25=interface count. */
typedef struct {
 uint32_t reason,node,vid,pid,ifnum,flags,cfg,ifdesc;
 uint8_t dev[18],config[62],iface[9];
} N55_DIAG;
uint32_t N55_MatchNodeDiag(const N39_READER*,uint32_t,uint32_t,const N50*,N55_DIAG*);
uint32_t N55_AttachNodeDiag(const N39_READER*,uint32_t,uint32_t,N50*,N55_DIAG*);
#endif
