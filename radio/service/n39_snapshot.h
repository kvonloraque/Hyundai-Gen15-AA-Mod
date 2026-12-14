#ifndef N39_SNAPSHOT_H
#define N39_SNAPSHOT_H
#include <stdint.h>
/* Experimental snapshot only. Caller already owns a valid, serialized native
 * probe context, pins the module, validates firmware and supplies safe copying.
 * No claim, native calls, ownership/ref acquisition, transfer, MMIO or DMA.
 * Captured addresses are diagnostic values, NOT retained usable handles.
 * Success does not establish a lease or quiescence. */
typedef uint32_t (*N39_READ)(void*,uint32_t,void*,uint32_t);
typedef struct {void *ctx; N39_READ read;} N39_READER;
enum {N39_UNKNOWN=0,N39_EHCI_TABLE_MATCH=1};
typedef struct {
 uint32_t kind,usb,bus,pipe,endpoint,descriptor,packet,refs,bus_table,pipe_table;
 uint32_t bm[8],pm[5];
} N39_SNAPSHOT;
/* Output remains unchanged on failure. Two reads reject observed changes;
 * consistency across reads does not establish atomicity or lifetime. */
uint32_t N39_Capture(const N39_READER*,uint32_t usb,N39_SNAPSHOT*);
#endif
