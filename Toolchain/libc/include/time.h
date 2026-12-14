#ifndef __B32_LIBC_TIME_H
#define __B32_LIBC_TIME_H
/* time.h: the clock. FPGC has no clock yet, so these fail
 * cleanly until a later step gives it one: time() returns (time_t)-1,
 * localtime() and gmtime() NULL, clock() (clock_t)-1. */
typedef long time_t;
typedef long clock_t;
struct tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;   /* 0-11 */
    int tm_year;  /* years since 1900 */
    int tm_wday;  /* 0-6, Sunday 0 */
    int tm_yday;  /* 0-365 */
    int tm_isdst;
};
time_t time(time_t *tloc);
struct tm *localtime(const time_t *t);
struct tm *gmtime(const time_t *t);
clock_t clock(void);
#include <stddef.h>
#define CLOCKS_PER_SEC 1000000
time_t mktime(struct tm *tm);
double difftime(time_t a, time_t b);
size_t strftime(char *s, size_t n, const char *fmt, const struct tm *tm);
char *asctime(const struct tm *tm); /* C99 7.23.3.1 */
char *ctime(const time_t *tloc); /* C99 7.23.3.2: asctime(localtime(tloc)) */
#endif