#ifndef HY_ASSERT_H
#define HY_ASSERT_H
#define assert(e) ((e)?(void)0:__builtin_trap())
#endif
