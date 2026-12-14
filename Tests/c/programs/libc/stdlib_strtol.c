#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include "inc/pr.h"
static void t(const char *s, int base) {
    char *end;
    long v;
    errno = 0;
    v = strtol(s, &end, base);
    pr(v); pr(end - s); pr(errno == ERANGE); nl();
}
static void tu(const char *s, int base) {
    char *end;
    unsigned long v;
    errno = 0;
    v = strtoul(s, &end, base);
    pru(v); pr(end - s); pr(errno == ERANGE); nl();
}
int main(void) {
    t("0", 10); t("123abc", 10); t("  \t\n-42", 10); t("+7", 10); t("", 10); t("   ", 10); t("-", 10); t("+-1", 10);
    t("0x1F", 16); t("0X1f", 0); t("1f", 16); t("0x", 16); t("0x", 0); t("0xg", 16); t("017", 0); t("08", 0); t("019", 8);
    t("zz", 36); t("ZZ", 36); t("101102", 2); t("777", 8); t("-0", 10);
    t("2147483647", 10); t("2147483648", 10); t("-2147483648", 10); t("-2147483649", 10); t("99999999999999999999x", 10);
    t("7fffffff", 16); t("80000000", 16); t("-80000000", 16);
    tu("4294967295", 10); tu("4294967296", 10); tu("-1", 10); tu("-4294967295", 10); tu("0xFFFFFFFF", 0); tu(" +12", 10); tu("x", 10);
    errno = 0; strtol("5", NULL, 10); pr(errno); nl();
    errno = 33; strtol("5", NULL, 10); pr(errno); nl();
    pr(atoi("  -123xyz")); pr(atoi("abc")); pr(atol("2000000000")); nl();
    pr(LONG_MAX == strtol("9999999999", NULL, 10)); pr(LONG_MIN == strtol("-9999999999", NULL, 10)); nl();
    return 0;
}
