#ifndef N49_MATCH_H
#define N49_MATCH_H
#include <stdint.h>
#define N49_CONFIG_MAX 512
/* Pure offline matching policy, no native handles or I/O. Caller must
 * supply coherent snapshots and prove the lifetime of the selected object. */
uint32_t N49_Match(const uint8_t *dev, uint32_t nd,
 const uint8_t *cfg, uint32_t nc, const uint8_t *iface, uint32_t ni,
 uint32_t firmware_ok, uint32_t direct_root, uint32_t ehci,
 uint32_t packet, uint32_t enabled, uint32_t already_bound);
#endif
