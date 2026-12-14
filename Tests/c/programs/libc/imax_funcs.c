#include <inttypes.h>
#include <stdio.h>
int main(void) {
    intmax_t a = imaxabs(-7);
    imaxdiv_t q = imaxdiv(-17, 5);
    char *end;
    intmax_t v = strtoimax("-123x", &end, 10);
    printf("%lld %lld %lld %s\n", (long long)a, (long long)q.quot, (long long)v, end);
    return 0;
}
