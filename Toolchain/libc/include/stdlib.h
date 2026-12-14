#ifndef __B32_LIBC_STDLIB_H
#define __B32_LIBC_STDLIB_H
#include <stddef.h>
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX 32767
typedef struct { int quot; int rem; } div_t;
typedef struct { long quot; long rem; } ldiv_t;
typedef struct { long long quot; long long rem; } lldiv_t;
int abs(int x);
long labs(long x);
long long llabs(long long x);
div_t div(int numer, int denom);
ldiv_t ldiv(long numer, long denom);
lldiv_t lldiv(long long numer, long long denom);
int atoi(const char *s);
long atol(const char *s);
long long atoll(const char *s);
long strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
long long strtoll(const char *s, char **end, int base);
unsigned long long strtoull(const char *s, char **end, int base);
double strtod(const char *s, char **end);
/* C99 7.20.1.3 and 7.20.1.4; long double is double here */
float strtof(const char *s, char **end);
long double strtold(const char *s, char **end);
void *malloc(size_t n);
void *calloc(size_t n, size_t size);
void *realloc(void *p, size_t n);
void free(void *p);
void __b32_heap_stats(unsigned long *live, unsigned long *peak, unsigned long *high); /* the heap's own counters, for --mem-stats on the model */
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
void *bsearch(const void *key, const void *base, size_t n, size_t size,
              int (*cmp)(const void *, const void *));
int rand(void);
void srand(unsigned seed);
void exit(int status);
void _Exit(int status); /* C99 7.20.4.4: no handlers, no flush */
void abort(void);
int atexit(void (*fn)(void));
int on_exit(void (*fn)(int, void *), void *arg);
char *getenv(const char *name);
int system(const char *command); /* for Doom */
#define MB_CUR_MAX 1 /* C99 7.20.1: only the "C" locale, one byte per character */
double atof(const char *s); /* for Doom */
#endif
