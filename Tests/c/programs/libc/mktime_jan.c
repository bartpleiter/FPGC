#include <stdio.h>
#include <string.h>
#include <time.h>
int main(void) {
    struct tm t;
    time_t r;
    memset(&t, 0, sizeof t);
    t.tm_year = 124; t.tm_mon = 0; t.tm_mday = 15; t.tm_hour = 12;
    r = mktime(&t);
    printf("%ld %d %d %d %d %d\n", (long)r, t.tm_year, t.tm_mon, t.tm_mday, t.tm_wday, t.tm_yday);
    return 0;
}
