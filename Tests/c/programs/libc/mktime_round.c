#include <stdio.h>
#include <time.h>
int main(void) {
    struct tm in = {0};
    time_t t;
    struct tm *back;
    in.tm_year = 100; in.tm_mon = 1; in.tm_mday = 32; in.tm_hour = 25; in.tm_min = 70; in.tm_sec = 3;
    in.tm_isdst = 0;
    t = mktime(&in);
    printf("%d %d %d %d %d %d\n", in.tm_year, in.tm_mon, in.tm_mday, in.tm_hour, in.tm_min, in.tm_sec);
    printf("%d\n", in.tm_wday);
    back = gmtime(&t);
    printf("%d %d %d %d %d\n", back->tm_year, back->tm_mon, back->tm_mday, back->tm_hour, back->tm_min);
    return 0;
}
