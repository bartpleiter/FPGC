#include <stdio.h>
#include <time.h>
int main(void) {
    struct tm t = {0};
    time_t a, b;
    t.tm_year = 100; t.tm_mon = 14; t.tm_mday = 1; t.tm_isdst = 0;
    a = mktime(&t);
    printf("%d %d %d\n", t.tm_year, t.tm_mon, t.tm_mday);
    t.tm_year = 101; t.tm_mon = 2; t.tm_mday = 1;
    b = mktime(&t);
    printf("%d\n", (int)(a - b));
    return 0;
}
