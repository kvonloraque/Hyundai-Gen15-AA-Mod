/* libmad 0.15.1b (GPL-2.0-or-later, (C) Underbit Technologies) compiled as one unit for the radio.
   Integer only: FPM_64BIT uses 32x32->64 bit multiplies, which MIPS II has (mult). The decoder.c
   front end (fork/pipe) and the timer string helper are not used. */
#if !defined(FPM_DEFAULT) && !defined(FPM_INTEL)
#define FPM_64BIT 1
#endif
#define NDEBUG 1
#define SIZEOF_INT 4
#define SIZEOF_LONG 4
#define SIZEOF_LONG_LONG 8
#define HAVE_LIMITS_H 1
#define HAVE_ASSERT_H 1
#define inline __inline__
#define sprintf(...) ((void)0)
#include "version.c"
#include "fixed.c"
#include "bit.c"
#include "timer.c"
#include "stream.c"
#include "frame.c"
#include "layer12.c"
#include "huffman.c"
#include "layer3.c"
/* last: synth.c redefines MAD_F_SCALEBITS for its pre-shifted D[] table, which must not reach layer3.c */
#include "synth.c"
#undef sprintf
