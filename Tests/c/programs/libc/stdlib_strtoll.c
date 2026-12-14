#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include "inc/pr.h"
static void t(const char *s, int base) {
    char *end;
    long long v;
    errno = 0;
    v = strtoll(s, &end, base);
    if (v < 0) { putchar('-'); prx(-(unsigned long long)v); } else prx((unsigned long long)v);
    pr(end - s); pr(errno == ERANGE); nl();
}
static void tu(const char *s, int base) {
    char *end;
    unsigned long long v;
    errno = 0;
    v = strtoull(s, &end, base);
    prx(v); pr(end - s); pr(errno == ERANGE); nl();
}
int main(void) {
    t("123456789012", 10); t("-123456789012", 10); t("9223372036854775807", 10); t("9223372036854775808", 10);
    t("-9223372036854775808", 10); t("-9223372036854775809", 10); t("0x7FFFFFFFFFFFFFFF", 0); t("  -0x10", 0); t("1y", 36);
    tu("18446744073709551615", 10); tu("18446744073709551616", 10); tu("-1", 10); tu("0xffffffffffffffff", 16); tu("01234567012345670123", 0);
    pr(LLONG_MAX == strtoll("99999999999999999999", NULL, 10)); pr(ULLONG_MAX == strtoull("99999999999999999999", NULL, 10)); nl();
    { long long a = atoll("-9000000000"); pr(a == -9000000000LL); pr(atoll(" 42") == 42); } nl();
    return 0;
}
