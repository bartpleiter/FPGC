#include <stdio.h>
#include <string.h>
#include <time.h>
int main(void) {
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = 124; t.tm_mon = 1; t.tm_mday = 29; t.tm_hour = 7;
    mktime(&t);
    printf("%d %d %d\n", t.tm_wday, t.tm_yday, t.tm_mday);
    memset(&t, 0, sizeof t);
    t.tm_year = 124; t.tm_mon = 2; t.tm_mday = 1;
    mktime(&t);
    printf("%d %d %d\n", t.tm_wday, t.tm_yday, t.tm_mon);
    memset(&t, 0, sizeof t);
    t.tm_year = 124; t.tm_mon = 13; t.tm_mday = 1;
    mktime(&t);
    printf("%d %d %d\n", t.tm_wday, t.tm_yday, t.tm_year);
    return 0;
}
