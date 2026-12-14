#ifndef HY_STDIO_H
#define HY_STDIO_H
#include <stddef.h>
#include <stdarg.h>
typedef struct HY_FILE FILE;
int _snprintf(char*,size_t,const char*,...);int _vsnprintf(char*,size_t,const char*,va_list);
#endif
