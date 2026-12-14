/* the rounding functions (C99 7.12.9.4-7.12.9.9): rint, nearbyint, lrint, llrint,
   round, lround, llround, trunc, each in its double, float and long double form.
   The values pass through a double, so an x87 excess precision (-m32) cannot hide a wrong result.
   Exact: each result is an integer (or a signed zero), so the checks are ==.
   rint, nearbyint, lrint, llrint round to nearest in the default rounding mode (ties to even);
   round, lround, llround round halfway cases away from zero; trunc drops the fraction.
   Printed: FAIL lines, one per wrong result. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)

int main(void) {
    /* ties to even */
    CHECK("rint(0.5)", rint(0.5), 0.0);
    CHECK("rint(1.5)", rint(1.5), 2.0);
    CHECK("rint(2.5)", rint(2.5), 2.0);
    CHECK("rint(-2.5)", rint(-2.5), -2.0);
    CHECK("rint(2.6)", rint(2.6), 3.0);
    CHECK("rint(-2.6)", rint(-2.6), -3.0);
    CHECK("rint(2^52+0.5)", rint(2251799813685248.5), 2251799813685248.0);
    CHECK("rint(2^52+1.5)", rint(2251799813685249.5), 2251799813685250.0);
    CHECK("nearbyint(2.5)", nearbyint(2.5), 2.0);
    CHECK("nearbyint(-0.5)", nearbyint(-0.5), -0.0);
    CHECK("1/rint(-0.5)", 1 / rint(-0.5), -1.0 / 0.0);   /* the sign of zero is kept */
    CHECK("lrint(2.5)", lrint(2.5), 2L);
    CHECK("lrint(3.5)", lrint(3.5), 4L);
    CHECK("lrint(-1.5)", lrint(-1.5), -2L);
    CHECK("llrint(-2.5)", llrint(-2.5), -2LL);
    CHECK("llrint(2^40+0.5)", llrint(1099511627776.5), 1099511627776LL);
    /* halfway away from zero */
    CHECK("round(0.5)", round(0.5), 1.0);
    CHECK("round(1.5)", round(1.5), 2.0);
    CHECK("round(2.5)", round(2.5), 3.0);
    CHECK("round(-0.5)", round(-0.5), -1.0);
    CHECK("round(-2.5)", round(-2.5), -3.0);
    CHECK("round(0.49999999999999994)", round(0.49999999999999994), 0.0);
    CHECK("round(2^52+0.5)", round(2251799813685248.5), 2251799813685249.0);
    CHECK("round(-2^52-0.5)", round(-2251799813685248.5), -2251799813685249.0);
    CHECK("round(-0.25)", round(-0.25), -0.0);
    CHECK("1/round(-0.25)", 1 / round(-0.25), -1.0 / 0.0);
    CHECK("lround(2.5)", lround(2.5), 3L);
    CHECK("lround(-2.5)", lround(-2.5), -3L);
    CHECK("llround(-0.5)", llround(-0.5), -1LL);
    CHECK("llround(2^40+0.5)", llround(1099511627776.5), 1099511627777LL);
    /* truncation */
    CHECK("trunc(2.7)", trunc(2.7), 2.0);
    CHECK("trunc(-2.7)", trunc(-2.7), -2.0);
    CHECK("trunc(0.9)", trunc(0.9), 0.0);
    CHECK("1/trunc(-0.9)", 1 / trunc(-0.9), -1.0 / 0.0);
    CHECK("trunc(-2^52-0.5)", trunc(-2251799813685248.5), -2251799813685248.0);
    CHECK("trunc(2^60)", trunc(1152921504606846976.0), 1152921504606846976.0);
    /* float forms */
    CHECK("rintf(2.5f)", rintf(2.5f), 2.0f);
    CHECK("rintf(4194304.5f)", rintf(4194304.5f), 4194304.0f);
    CHECK("nearbyintf(-1.5f)", nearbyintf(-1.5f), -2.0f);
    CHECK("lrintf(3.5f)", lrintf(3.5f), 4L);
    CHECK("llrintf(-2.5f)", llrintf(-2.5f), -2LL);
    CHECK("roundf(0.49999997f)", roundf(0.49999997f), 0.0f);
    CHECK("roundf(4194304.5f)", roundf(4194304.5f), 4194305.0f);
    CHECK("roundf(-2.5f)", roundf(-2.5f), -3.0f);
    CHECK("lroundf(-2.5f)", lroundf(-2.5f), -3L);
    CHECK("llroundf(2.5f)", llroundf(2.5f), 3LL);
    CHECK("truncf(-2.7f)", truncf(-2.7f), -2.0f);
    CHECK("truncf(8388609.0f)", truncf(8388609.0f), 8388609.0f);
    /* long double forms (on b32 long double is double; on the host, 64 bits of mantissa) */
    CHECK("rintl(2.5L)", rintl(2.5L), 2.0L);
    CHECK("nearbyintl(-0.5L)", nearbyintl(-0.5L), -0.0L);
    CHECK("lrintl(3.5L)", lrintl(3.5L), 4L);
    CHECK("llrintl(-2.5L)", llrintl(-2.5L), -2LL);
    CHECK("roundl(0.5L)", roundl(0.5L), 1.0L);
    CHECK("roundl(0.49999999999999994L)", roundl(0.49999999999999994L), 0.0L);
    CHECK("lroundl(-2.5L)", lroundl(-2.5L), -3L);
    CHECK("llroundl(-0.5L)", llroundl(-0.5L), -1LL);
    CHECK("truncl(-2.7L)", truncl(-2.7L), -2.0L);
    printf("test 01 rounding: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
