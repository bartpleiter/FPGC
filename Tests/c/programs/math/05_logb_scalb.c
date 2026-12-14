/* ilogb, logb, scalbn, scalbln (C99 7.12.6.5, 7.12.6.6, 7.12.6.12, 7.12.6.13), in
   their double, float and long double forms. Exact: the exponent is an integer, and scalbn and
   scalbln multiply by a power of two, rounding once (ties to even, so 1.5 * 2^-149 in float goes to
   2 * 2^-149). The long double cases use exponents that are in range on both the host (80-bit) and
   b32 (53 bits). The macros FP_ILOGB0 and FP_ILOGBNAN are in 13_macros.c.
   Printed: FAIL lines. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)
#define CHECKI(name, got, want) do { if ((long)(got) != (long)(want)) { \
    printf("FAIL %s: got %ld, want %ld\n", name, (long)(got), (long)(want)); bad++; } } while (0)

int main(void) {
    double inf = 1.0 / 0.0, nz = -0.0;
    double mx = 1.7976931348623157e308, mn = 4.9406564584124654e-324;
    /* ilogb: the unbiased exponent of x (7.12.6.5) */
    CHECKI("ilogb(1)", ilogb(1.0), 0);
    CHECKI("ilogb(0.75)", ilogb(0.75), -1);
    CHECKI("ilogb(1024.5)", ilogb(1024.5), 10);
    CHECKI("ilogb(-3)", ilogb(-3.0), 1);
    CHECKI("ilogb(2^-1022)", ilogb(2.2250738585072014e-308), -1022);
    CHECKI("ilogb(2^-1074)", ilogb(mn), -1074);
    CHECKI("ilogb(max)", ilogb(mx), 1023);
    CHECKI("ilogbf(1)", ilogbf(1.0f), 0);
    CHECKI("ilogbf(0.75f)", ilogbf(0.75f), -1);
    CHECKI("ilogbf(2^-149)", ilogbf(0x1p-149f), -149);
    CHECKI("ilogbl(3)", ilogbl(3.0L), 1);
    CHECKI("ilogbl(0.125)", ilogbl(0.125L), -3);
    /* logb: the same exponent as a floating value; logb(0) = -inf, logb(inf) = +inf (F.9.3.5) */
    CHECK("logb(1024)", logb(1024.0), 10.0);
    CHECK("logb(-3)", logb(-3.0), 1.0);
    CHECK("logb(2^-1074)", logb(mn), -1074.0);
    CHECK("logb(max)", logb(mx), 1023.0);
    CHECK("logb(0)", logb(0.0), -inf);
    CHECK("logb(-0)", logb(nz), -inf);
    CHECK("logb(inf)", logb(inf), inf);
    CHECK("logbf(0.5f)", logbf(0.5f), -1.0f);
    CHECK("logbl(1024)", logbl(1024.0L), 10.0L);
    /* scalbn(x, n) = x * 2^n (7.12.6.13) */
    CHECK("scalbn(1,10)", scalbn(1.0, 10), 1024.0);
    CHECK("scalbn(3,-1)", scalbn(3.0, -1), 1.5);
    CHECK("scalbn(1,1024)", scalbn(1.0, 1024), inf);             /* overflow */
    CHECK("scalbn(1,-1075)", scalbn(1.0, -1075), 0.0);           /* 2^-1075 is a tie: to even, 0 */
    CHECK("scalbn(1.5,-1075)", scalbn(1.5, -1075), mn);          /* above the tie: 2^-1074 */
    CHECK("scalbn(mn,1074)", scalbn(mn, 1074), 1.0);
    CHECK("scalbn(max,-1)", scalbn(mx, -1), mx / 2);
    CHECK("scalbn(inf,-5)", scalbn(inf, -5), inf);
    CHECK("1/scalbn(-0,3)", 1 / scalbn(nz, 3), -inf);
    CHECK("scalbn(0.1,-3)", scalbn(0.1, -3), 0.1 / 8);           /* exact: a power of two */
    CHECK("scalbnf(1.5,3)", scalbnf(1.5f, 3), 12.0f);
    CHECK("scalbnf(3,-2)", scalbnf(3.0f, -2), 0.75f);
    CHECK("scalbnf(1,-150)", scalbnf(1.0f, -150), 0.0f);
    CHECK("scalbnl(1,-2)", scalbnl(1.0L, -2), 0.25L);
    CHECK("scalbnl(-1,4)", scalbnl(-1.0L, 4), -16.0L);
    /* scalbln(x, n): the same with a long n */
    CHECK("scalbln(1,10L)", scalbln(1.0, 10L), 1024.0);
    CHECK("scalbln(1,-1075L)", scalbln(1.0, -1075L), 0.0);
    CHECK("scalbln(mn,1074L)", scalbln(mn, 1074L), 1.0);
    CHECK("scalbln(-0.5,2L)", scalbln(-0.5, 2L), -2.0);
    CHECK("scalblnf(1.5,-149L)", scalblnf(1.5f, -149L), 0x1p-148f);   /* a tie: to even, 2 * 2^-149 */
    CHECK("scalblnf(1,3L)", scalblnf(1.0f, 3L), 8.0f);
    CHECK("scalblnl(1,5L)", scalblnl(1.0L, 5L), 32.0L);
    printf("test 05 ilogb, logb, scalbn: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
