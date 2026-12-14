/* Minimal stdint for the CE 5/6 MIPS compiler (C89). 32-bit target only. */
#ifndef STDINT97_H
#define STDINT97_H
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned int uintptr_t;
#define UINT32_MAX 0xffffffffU
#define S97_CAT2(a,b) a##b
#define S97_CAT(a,b) S97_CAT2(a,b)
#define _Static_assert(cond,msg) typedef char S97_CAT(static_assertion_,__LINE__)[(cond)?1:-1]
#endif
