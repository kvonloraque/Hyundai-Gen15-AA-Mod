/* Minimal stdlib.h for the freestanding WinCE MIPS build: functions come from coredll.dll. */
#ifndef CE_STDLIB_H
#define CE_STDLIB_H
#include <stddef.h>
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void qsort(void *b, size_t n, size_t s, int (*cmp)(const void *, const void *));
#endif
