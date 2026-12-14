/* copysign, nan, nextafter, nexttoward (C99 7.12.11.1, 7.12.11.2, 7.12.11.3), in
   their double, float and long double forms. Exact: copysign and nextafter results are exact
   values, so the checks are == (through a double, as in 01_round.c). A zero's sign is read as
   1/x. nan's payload is implementation-defined (7.12.11.2), so only NaN-ness and the sign are checked.
   nextafter(x,y) with x == y gives y (7.12.11.3 / F.9.3); a nextafter from a zero to a zero keeps the
   sign of y. The long double epsilon is measured, since long double is 80 bits on the host and 53
   bits on b32. Printed: FAIL lines. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)
#define CHECKB(name, ok) do { if (!(ok)) { printf("FAIL %s\n", name); bad++; } } while (0)

int main(void) {
    double inf = 1.0 / 0.0, nz = -0.0;  /* -0.0 */
    long double epsl = 1.0L;
    while (1.0L + epsl / 2 != 1.0L) epsl /= 2;          /* the long double epsilon, measured */
    /* copysign: the magnitude of x, the sign of y (zeros, infinities and NaNs included) */
    CHECK("copysign(3,-0.0)", copysign(3.0, nz), -3.0);
    CHECK("copysign(-3,1)", copysign(-3.0, 1.0), 3.0);
    CHECK("copysign(-3,-1)", copysign(-3.0, -1.0), -3.0);
    CHECK("copysign(-2^-1074,1)", copysign(4.9406564584124654e-324, 1.0), 4.9406564584124654e-324);
    CHECK("copysign(inf,-1)", copysign(inf, -1.0), -inf);
    CHECK("copysign(0,-1)", 1 / copysign(0.0, -1.0), -inf);
    CHECK("copysign(-0,1)", 1 / copysign(nz, 1.0), inf);
    CHECKB("copysign(1,copysign(nan,-1)) < 0", copysign(1.0, copysign(nan(""), -1.0)) < 0);
    CHECKB("copysign(1,copysign(nan,1)) > 0", copysign(1.0, copysign(nan(""), 1.0)) > 0);
    CHECK("copysignf(3,-0.0f)", copysignf(3.0f, -0.0f), -3.0f);
    CHECK("copysignl(-3,1)", copysignl(-3.0L, 1.0L), 3.0L);
    CHECK("1/copysignl(0,-1)", 1 / copysignl(0.0L, -1.0L), -inf);
    /* nan: NaN-ness */
    CHECKB("isnan(nan(\"\"))", nan("") != nan(""));
    CHECKB("isnan(nan(\"12\"))", nan("12") != nan("12"));
    CHECKB("isnan(nanf(\"\"))", nanf("") != nanf(""));
    CHECKB("isnan(nanl(\"\"))", nanl("") != nanl(""));
    CHECKB("nan(\"\") has sign +", copysign(1.0, nan("")) > 0);
    /* nextafter: the next representable value after x towards y */
    CHECK("nextafter(1,2)", nextafter(1.0, 2.0), 1.0 + 2.220446049250313e-16);
    CHECK("nextafter(1,0)", nextafter(1.0, 0.0), 1.0 - 1.1102230246251565e-16);
    CHECK("nextafter(0,1)", nextafter(0.0, 1.0), 4.9406564584124654e-324);
    CHECK("nextafter(0,-1)", nextafter(0.0, -1.0), -4.9406564584124654e-324);
    CHECK("nextafter(-2^-1074,0)", nextafter(-4.9406564584124654e-324, 0.0), -0.0);
    CHECK("1/nextafter(-0,0)", 1 / nextafter(nz, 0.0), inf);
    CHECK("nextafter(DBL_MAX,inf)", nextafter(1.7976931348623157e308, inf), inf);
    CHECK("nextafter(inf,0)", nextafter(inf, 0.0), 1.7976931348623157e308);
    CHECK("nextafter(1,1)", nextafter(1.0, 1.0), 1.0);
    CHECK("nextafter(2^-1022,0)", nextafter(2.2250738585072014e-308, 0.0), 2.2250738585072009e-308);
    CHECK("nextafterf(1,2)", nextafterf(1.0f, 2.0f), 1.0f + 0x1p-23f);
    CHECK("nextafterf(0,1)", nextafterf(0.0f, 1.0f), 0x1p-149f);
    CHECK("nextafterf(1,0)", nextafterf(1.0f, 0.0f), 1.0f - 0x1p-24f);
    CHECK("nextafterl(1,2)-1", nextafterl(1.0L, 2.0L) - 1.0L, epsl);
    CHECKB("nextafterl(0,1) > 0 (or underflow to 0)", nextafterl(0.0L, 1.0L) >= 0);
    CHECK("nextafterl(1,0)", nextafterl(1.0L, 0.0L), 1.0L - epsl / 2);
    /* nexttoward: the second argument is a long double */
    CHECK("nexttoward(1,2)", nexttoward(1.0, 2.0L), 1.0 + 2.220446049250313e-16);
    CHECK("nexttoward(0,-1)", nexttoward(0.0, -1.0L), -4.9406564584124654e-324);
    CHECK("nexttowardf(1,0)", nexttowardf(1.0f, 0.0L), 1.0f - 0x1p-24f);
    CHECK("nexttowardl(1,2)-1", nexttowardl(1.0L, 2.0L) - 1.0L, epsl);
    CHECK("nexttoward(inf,0)", nexttoward(inf, 0.0L), 1.7976931348623157e308);
    printf("test 03 copysign, nan, nextafter: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
