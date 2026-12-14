/* printf's %f %e %g and strtod, against the host's glibc, digit for digit.
   glibc converts exactly (the binary value's decimal expansion, rounded to nearest-even), and
   strtod rounds the decimal string correctly; so must libc. NaN is printed only positive. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long long seed = 0xD1B54A32D192ED03ULL;
static unsigned long long next(void) {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
}

static double from_bits(unsigned long long b) {
    double d;
    memcpy(&d, &b, sizeof d);
    return d;
}

static unsigned long long bits(double d) {
    unsigned long long b;
    memcpy(&b, &d, sizeof b);
    return b;
}

static const double fixed[] = {
    0.0, -0.0, 1.0, -1.0, 0.5, 0.1, 0.2, 0.3, 1.5, 2.5, 3.25, 9.5, 99.5, 0.125, 1e-5, 123456.789,
    1e15, 1e16, 1e17, 9007199254740993.0, 4.9e-324, 2.2250738585072014e-308, 1.7976931348623157e308,
    0.045, 1.005, 2.675, 1e21, 1e22, 1e23, 5e-324, 0.1 + 0.2,
};

int main(void) {
    char buf[400];
    int i;
    for (i = 0; i < (int)(sizeof fixed / sizeof fixed[0]); i++) {
        double x = fixed[i];
        printf("%d: [%f] [%e] [%g] [%.0f] [%.3f] [%.10e] [%.17g] [%12.4e] [%-12.2f] [%+g] [% e] [%#g] [%#.0f]\n",
               i, x, x, x, x, x, x, x, x, x, x, x, x, x);
    }
    printf("[%f] [%e] [%g] [%5.1f] [%-6g] [%f]\n", from_bits(0x7FF0000000000000ULL),
           from_bits(0xFFF0000000000000ULL), from_bits(0x7FF0000000000000ULL),
           from_bits(0x7FF8000000000000ULL), from_bits(0x7FF8000000000000ULL), (double)1.0f / 3);
    for (i = 0; i < 300; i++) {
        unsigned long long r = next();
        double x;
        if (r & 1)
            x = from_bits(next() & 0xFFEFFFFFFFFFFFFFULL);          /* any finite value */
        else                                                      /* moderate magnitudes */
            x = from_bits((next() & 0x800FFFFFFFFFFFFFULL) | ((unsigned long long)(1023 + (int)((r >> 8) % 120) - 60) << 52));
        printf("r%d: [%.17g] [%e] [%g] [%.12g]", i, x, x, x, x);
        if (x > -1e20 && x < 1e20)
            printf(" [%f] [%.2f] [%.20f]", x, x, x);
        sprintf(buf, "%.17g", x);
        printf(" %d", bits(strtod(buf, 0)) == bits(x));
        sprintf(buf, "%.*e", (int)(r >> 40) % 25, x);
        printf(" %llx\n", bits(strtod(buf, 0)));
    }
    {
        static const char *s[] = { "0", "-0", "1e-400", "1e400", "-1e400", "0x1.8p3", "  12.5e1xyz", "inf",
                                   "-Infinity", "nan", ".5", "5.", "1e", "2.2250738585072011e-308",
                                   "2.4703282292062327e-324", "2.4703282292062328e-324",
                                   "179769313486231580793728971405301e276",
                                   "0.1000000000000000055511151231257827021181583404541015625",
                                   "123456789012345678901234567890", "000001.00000", "-", "" };
        for (i = 0; i < (int)(sizeof s / sizeof s[0]); i++) {
            char *end;
            double x = strtod(s[i], &end);
            printf("s%d: %llx %d\n", i, x != x ? 0x7FF8000000000000ULL : bits(x), (int)(end - s[i]));
        }
    }
    return 0;
}
