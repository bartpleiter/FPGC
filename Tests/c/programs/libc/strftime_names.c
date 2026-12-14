#include <stdio.h>
#include <string.h>
#include <time.h>
int main(void) {
    struct tm t;
    char buf[64];
    memset(&t, 0, sizeof t);
    t.tm_year = 124; t.tm_mon = 1; t.tm_mday = 29; t.tm_hour = 7; t.tm_min = 5; t.tm_sec = 9;
    t.tm_wday = 4; t.tm_yday = 59;
    strftime(buf, sizeof buf, "%a %b", &t);
    printf("[%s]\n", buf);
    return 0;
}
