/* fdim, fmax, fmin, fma (C99 7.12.12.1-7.12.12.3, 7.12.13.4), in their double, float
   and long double forms. Exact: each result is exact or one correctly rounded result that C99 fixes;
   fma's cases are chosen so that a multiply-then-add (two roundings) gives a different answer.
   Where the values differ on the host (80-bit long double) and on b32 (53 bits), the cases are
   chosen so both give the same answer. Printed: FAIL lines. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)
#define CHECKB(name, ok) do { if (!(ok)) { printf("FAIL %s\n", name); bad++; } } while (0)

int main(void) {
    double inf = 1.0 / 0.0, nan0 = nan(""), u = 0x1p-52, mx = 1.7976931348623157e308;
    /* fdim: x - y if x > y, else +0 */
    CHECK("fdim(5,3)", fdim(5.0, 3.0), 2.0);
    CHECK("fdim(-3,-5)", fdim(-3.0, -5.0), 2.0);
    CHECK("fdim(3,5)", fdim(3.0, 5.0), 0.0);
    CHECK("1/fdim(3,5)", 1 / fdim(3.0, 5.0), inf);             /* +0, not -0 */
    CHECK("1/fdim(-0,0)", 1 / fdim(-0.0, 0.0), inf);
    CHECK("fdim(1e308,-1e308)", fdim(1e308, -1e308), inf);     /* overflow is inf, not a wrap */
    CHECK("fdim(2^-1074,0)", fdim(4.9406564584124654e-324, 0.0), 4.9406564584124654e-324);
    CHECK("fdimf(5,3)", fdimf(5.0f, 3.0f), 2.0f);
    CHECK("fdimf(3,5)", fdimf(3.0f, 5.0f), 0.0f);
    CHECK("fdiml(-3,-5)", fdiml(-3.0L, -5.0L), 2.0L);
    /* fmax, fmin: the larger, the smaller; a NaN argument gives the other one (F.9.9.2) */
    CHECK("fmax(1,2)", fmax(1.0, 2.0), 2.0);
    CHECK("fmax(-inf,-1)", fmax(-inf, -1.0), -1.0);
    CHECK("fmax(nan,2)", fmax(nan0, 2.0), 2.0);
    CHECK("fmax(2,nan)", fmax(2.0, nan0), 2.0);
    CHECKB("fmax(nan,nan) is NaN", fmax(nan0, nan0) != fmax(nan0, nan0));
    CHECK("fmin(1,2)", fmin(1.0, 2.0), 1.0);
    CHECK("fmin(-inf,-1)", fmin(-inf, -1.0), -inf);
    CHECK("fmin(nan,3)", fmin(nan0, 3.0), 3.0);
    CHECK("fmin(-3,nan)", fmin(-3.0, nan0), -3.0);
    CHECKB("fmin(nan,nan) is NaN", fmin(nan0, nan0) != fmin(nan0, nan0));
    CHECK("fmaxf(2,nan)", fmaxf(2.0f, nan0), 2.0f);
    CHECK("fminf(1,2)", fminf(1.0f, 2.0f), 1.0f);
    CHECK("fmaxl(-inf,-1)", fmaxl(-inf, -1.0L), -1.0L);
    CHECK("fminl(nan,3)", fminl(nan0, 3.0L), 3.0L);
    /* fma(x, y, z) = x*y + z with one rounding */
    CHECK("fma(2,3,4)", fma(2.0, 3.0, 4.0), 10.0);
    CHECK("fma(0.1,10,-1)", fma(0.1, 10.0, -1.0), 0x1p-54);    /* 0.1 is 3602879701896397 * 2^-55 */
    CHECK("fma(1+u,1+u,-(1+2u))", fma(1.0 + u, 1.0 + u, -(1.0 + 2 * u)), 0x1p-104);
    CHECK("fma(max,2,-max)", fma(mx, 2.0, -mx), mx);            /* the product is not rounded */
    CHECK("fma(1e-300,1e-300,0)", fma(1e-300, 1e-300, 0.0), 0.0 * 1e-300);
    CHECK("fma(0,5,-0)", fma(0.0, 5.0, -0.0), 0.0);
    CHECK("fmaf(1+2^-23,1+2^-23,-(1+2^-22))", fmaf(1.0f + 0x1p-23f, 1.0f + 0x1p-23f, -(1.0f + 0x1p-22f)), 0x1p-46f);
    CHECK("fmaf(2,3,4)", fmaf(2.0f, 3.0f, 4.0f), 10.0f);
    CHECK("fmal(1+u,1+u,-(1+2u))", fmal(1.0L + u, 1.0L + u, -(1.0L + 2 * u)), 0x1p-104L);
    CHECK("fmal(2,3,4)", fmal(2.0L, 3.0L, 4.0L), 10.0L);
    printf("test 04 fdim, fmax, fmin, fma: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
