/* variadic calls with int and long long arguments, values live around them */
#include <stdarg.h>
#include <stdio.h>

static long long total(int n, ...)
{
    va_list ap;
    long long t = 0;
    int i;
    va_start(ap, n);
    for (i = 0; i < n; i++) {
        if (i % 3 == 2)
            t += va_arg(ap, long long);
        else
            t -= va_arg(ap, int);
    }
    va_end(ap);
    return t;
}

int main(void)
{
    int a = 7, b = -2;
    long long big = 0x123456789LL;
    long long r = total(6, a, b, big, a * b, a + b, big * 3);
    int after = a * 100 + b;
    long long r2 = total(3, after, a, -big) + r;
    printf("%lld %lld %d %d %d %lld\n", r, r2, a, b, after, big);
    printf("%d %s %c %lld %u %x %d\n", a, "mid", 'q', big, 4000000000u, 0xbeef, b);
    return (int)(r2 & 0x7f);
}
