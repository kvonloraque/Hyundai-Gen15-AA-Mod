#ifndef N52_COMMIT_H
#define N52_COMMIT_H
#include "n50_lifecycle.h"
/* Caller must serialize and provide a fresh native view. No native calls.
 * Empty during PENDING is ambiguous: parent notification may still be running.
 * This is not a proof of native commit/abort or of safe module unload. */
enum {N52_WAIT=0,N52_CONFIRMED=1,N52_FAULT=2};
uint32_t N52_Observe(N50 *s,const N50_View *v);
#endif
