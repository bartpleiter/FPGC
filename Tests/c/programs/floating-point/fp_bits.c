/* IEEE double and float, bit for bit against the host: the soft-float runtime.
   Operands: random bit patterns mixed with special values (zeros, subnormals, the largest and
   smallest normals, infinities, NaN). NaN results print as "nan": their payload is not specified. */
#include <stdio.h>
#include <string.h>

static unsigned long long seed = 0x9E3779B97F4A7C15ULL;
static unsigned long long next(void) {
    seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17;
    return seed;
}

static const unsigned long long special[] = {
    0x0000000000000000ULL, 0x8000000000000000ULL, 0x0000000000000001ULL, 0x000FFFFFFFFFFFFFULL,
    0x0010000000000000ULL, 0x7FEFFFFFFFFFFFFFULL, 0x7FF0000000000000ULL, 0xFFF0000000000000ULL,
    0x3FF0000000000000ULL, 0xBFF0000000000000ULL, 0x3FE0000000000000ULL, 0x4340000000000000ULL,
    0x3CB0000000000000ULL, 0x8008000000000000ULL, 0x0360000000000000ULL, 0x7FF8000000000000ULL,
};

static double operand(void) {
    unsigned long long r = next(), b;
    double d;
    switch (r & 3) {
    case 0: b = special[(r >> 8) & 15]; break;
    case 1: b = next(); break;                                         /* any pattern */
    case 2: b = (next() & 0x800FFFFFFFFFFFFFULL) | ((unsigned long long)(1023 + (int)((r >> 8) % 64) - 32) << 52); break;
    default: b = next() & 0x801FFFFFFFFFFFFFULL; break;               /* subnormal or tiny */
    }
    memcpy(&d, &b, sizeof d);
    return d;
}

static void show(double d) {
    unsigned long long b;
    if (d != d) { printf(" nan"); return; }
    memcpy(&b, &d, sizeof(double));
    printf(" %llx", b);
}

static void showf(float f) {
    unsigned b;
    if (f != f) { printf(" nan"); return; }
    memcpy(&b, &f, sizeof f);
    printf(" %x", b);
}

int main(void) {
    int i;
    for (i = 0; i < 400; i++) {
        double a = operand(), b = operand();
        printf("%d:", i);
        show(a + b); show(a - b); show(a * b); show(a / b);
        printf(" %d%d%d%d%d%d", a < b, a <= b, a > b, a >= b, a == b, a != b);
        showf((float)a);
        show((double)(float)b);
        if (a > -2147483648.0 && a < 2147483648.0) printf(" %d", (int)a);
        if (a > -1.0 && a < 4294967296.0) printf(" %u", (unsigned)a);
        if (a > -9.2e18 && a < 9.2e18) printf(" %lld", (long long)a);
        show((double)(int)(next() >> 32)); show((double)(unsigned)(next() >> 32));
        show((double)(long long)next()); show((double)(unsigned long long)next());
        printf("\n");
    }
    for (i = 0; i < 200; i++) {
        float x = (float)operand(), y = (float)operand();
        printf("f%d:", i);
        showf(x + y); showf(x - y); showf(x * y); showf(x / y);
        printf(" %d%d%d\n", x < y, x == y, x > y);
    }
    return 0;
}
