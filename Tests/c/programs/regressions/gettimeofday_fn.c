/* gettimeofday (libc/time.c): the time since reset, seconds and
 * microseconds (native Linux gives the time of day; both are >= 0). */
#include <sys/time.h>
#include <stdio.h>
int main(void)
{
    struct timeval tv;
    int r = gettimeofday(&tv, NULL);
    printf("%d %d %d\n", r, tv.tv_sec >= 0, tv.tv_usec < 1000000);
    return 0;
}
