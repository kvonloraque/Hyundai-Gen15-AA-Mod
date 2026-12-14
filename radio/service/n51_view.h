#ifndef N51_VIEW_H
#define N51_VIEW_H
#include "n50_lifecycle.h"
/* Actual registrar layout, read-only. Must be invoked under a proven native
 * serialization boundary, after attach/detach has returned. This routine
 * cannot itself establish the lock contract or a USB/DMA lease. */
typedef uint32_t (*N51_Read)(void*,uint32_t,void*,uint32_t);
typedef struct {void *ctx; N51_Read read; uint32_t registration,ops,name,active_callbacks;} N51_Input;
uint32_t N51_View(const N51_Input*, N50_View*);
#endif
