#include <stdio.h>
#include <string.h>
#include <time.h>
int main(void) {
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = 124; t.tm_mon = 14; t.tm_mday = 0; t.tm_hour = 25; t.tm_min = 61; t.tm_sec = 3;
    t.tm_isdst = 0;
    mktime(&t);
    printf("%d %d %d %d %d %d %d %d\n", t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, t.tm_wday, t.tm_yday);
    return 0;
}
