#include <stdio.h>
#include <string.h>
#include <time.h>
/* C99 7.23.3.5p3: a result that does not fit returns 0 (the array is then indeterminate, so not printed) */
int main(void) {
    struct tm t = {0};
    char buf[16];
    size_t n;
    t.tm_year = 124; t.tm_mon = 0; t.tm_mday = 2;
    memset(buf, 'z', sizeof buf);
    n = strftime(buf, 5, "%Y-%m-%d", &t);
    printf("%d\n", (int)n);
    n = strftime(buf, 10, "%Y-%m-%d", &t);
    printf("%d\n", (int)n);
    n = strftime(buf, 11, "%Y-%m-%d", &t);
    printf("%d [%s]\n", (int)n, buf);
    return 0;
}
