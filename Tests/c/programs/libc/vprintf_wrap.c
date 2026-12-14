#include <stdio.h>
#include <stdarg.h>
#include <string.h>
static int logf_(const char *tag, const char *fmt, ...) {
    va_list ap, aq;
    char buf[64];
    int n, m;
    va_start(ap, fmt);
    va_copy(aq, ap);
    n = vsnprintf(buf, sizeof buf, fmt, ap);
    m = printf("%s: ", tag);
    m += vprintf(fmt, aq);
    va_end(aq);
    va_end(ap);
    printf(" (%d %d %s)\n", n, m, buf);
    return n;
}
static int twice(const char *fmt, ...) {
    va_list ap;
    char a[40];
    int r1, r2;
    va_start(ap, fmt); r1 = vsprintf(a, fmt, ap); va_end(ap);
    va_start(ap, fmt); r2 = vfprintf(stdout, fmt, ap); va_end(ap);
    printf("|%d %d %d\n", r1, r2, strcmp(a, "") != 0);
    va_start(ap, fmt); r1 = vfprintf(stderr, fmt, ap); va_end(ap);
    return r1;
}
int main(void) {
    logf_("info", "%d + %d = %d", 2, 3, 5);
    logf_("long", "%lld %llx %s %c", -9000000000LL, 0xfedcba9876543210ULL, "str", '!');
    logf_("empty", "");
    printf("%d\n", twice("%5s|%-4d|%u", "ab", -7, 3000000000u));
    printf("%d\n", fprintf(stderr, "to stderr %d\n", 42));
    printf("%d\n", fprintf(stdout, "to stdout %d\n", 42));
    return 0;
}
