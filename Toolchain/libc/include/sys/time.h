#ifndef __B32_LIBC_SYS_TIME_H
#define __B32_LIBC_SYS_TIME_H
/* sys/time.h: timeval and gettimeofday (for Doom). There is no wall
 * clock, only the core cycle counter (as time.h's time() already uses), so
 * gettimeofday() gives the time since reset: seconds and microseconds at
 * the ~1 GHz the core runs at. */
#include <sys/types.h>
struct timeval {
    time_t tv_sec;
    suseconds_t tv_usec;
};
struct timezone {
    int tz_minuteswest;
    int tz_dsttime;
};
int gettimeofday(struct timeval *tp, struct timezone *tzp);
#endif