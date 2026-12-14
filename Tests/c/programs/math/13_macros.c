/* the macros of C99 7.12: the classification macros (7.12.3) and the comparison macros
   (7.12.14), FP_ILOGB0 and FP_ILOGBNAN (7.12.6.5), math_errhandling, MATH_ERRNO, MATH_ERREXCEPT
   (7.12p9), float_t and double_t (7.12p4), HUGE_VAL, HUGE_VALF, HUGE_VALL, INFINITY, NAN (7.12p5),
   and modf and its long double form (7.12.6.12). The values of FP_ILOGB0, FP_ILOGBNAN and
   math_errhandling are implementation-defined within what C99 allows, so they are checked against
   those ranges and not printed. errno and the exception flags are not checked.
   Printed: FAIL lines. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECKB(name, ok) do { if (!(ok)) { printf("FAIL %s\n", name); bad++; } } while (0)

int main(void) {
    double inf = 1.0 / 0.0, nan0 = nan(""), mn = 4.9406564584124654e-324, nz = -0.0;
    double ip;
    /* FP_ILOGB0 is INT_MIN or -INT_MAX; FP_ILOGBNAN is INT_MIN or INT_MAX (7.12.6.5) */
    CHECKB("FP_ILOGB0 range", FP_ILOGB0 == -2147483647 - 1 || FP_ILOGB0 == -2147483647);
    CHECKB("FP_ILOGBNAN range", FP_ILOGBNAN == -2147483647 - 1 || FP_ILOGBNAN == 2147483647);
    CHECKB("ilogb(0) == FP_ILOGB0", ilogb(0.0) == FP_ILOGB0);
    CHECKB("ilogb(nan) == FP_ILOGBNAN", ilogb(nan0) == FP_ILOGBNAN);
    CHECKB("ilogb(inf) is large", ilogb(inf) > 1000000);
    /* fpclassify and the classification macros */
    CHECKB("fpclassify(0) == FP_ZERO", fpclassify(0.0) == FP_ZERO);
    CHECKB("fpclassify(-0) == FP_ZERO", fpclassify(nz) == FP_ZERO);
    CHECKB("fpclassify(1) == FP_NORMAL", fpclassify(1.0) == FP_NORMAL);
    CHECKB("fpclassify(2^-1074) == FP_SUBNORMAL", fpclassify(mn) == FP_SUBNORMAL);
    CHECKB("fpclassify(inf) == FP_INFINITE", fpclassify(inf) == FP_INFINITE);
    CHECKB("fpclassify(nan) == FP_NAN", fpclassify(nan0) == FP_NAN);
    CHECKB("fpclassify(1.0f) == FP_NORMAL", fpclassify(1.0f) == FP_NORMAL);
    CHECKB("isnan(nan)", isnan(nan0));
    CHECKB("!isnan(inf)", !isnan(inf));
    CHECKB("isinf(-inf)", isinf(-inf));
    CHECKB("!isinf(max)", !isinf(1.7976931348623157e308));
    CHECKB("isfinite(max)", isfinite(1.7976931348623157e308));
    CHECKB("!isfinite(nan)", !isfinite(nan0));
    CHECKB("isnormal(1)", isnormal(1.0));
    CHECKB("!isnormal(2^-1074)", !isnormal(mn));
    CHECKB("!isnormal(0)", !isnormal(0.0));
    CHECKB("signbit(-0)", signbit(nz) != 0);
    CHECKB("!signbit(+0)", signbit(0.0) == 0);
    CHECKB("signbit(-inf)", signbit(-inf) != 0);
    CHECKB("signbit(-1.5f)", signbit(-1.5f) != 0);
    CHECKB("!signbit(nan)", signbit(nan0) == 0);
    CHECKB("signbit(-nan)", signbit(-nan0) != 0);
    /* the comparison macros: false for an unordered pair, and the unordered test */
    CHECKB("isgreater(2,1)", isgreater(2.0, 1.0));
    CHECKB("!isgreater(nan,1)", !isgreater(nan0, 1.0));
    CHECKB("isgreaterequal(1,1)", isgreaterequal(1.0, 1.0));
    CHECKB("isless(1,2)", isless(1.0, 2.0));
    CHECKB("!isless(nan,2)", !isless(nan0, 2.0));
    CHECKB("islessequal(2,2)", islessequal(2.0, 2.0));
    CHECKB("islessgreater(1,2)", islessgreater(1.0, 2.0));
    CHECKB("!islessgreater(nan,2)", !islessgreater(nan0, 2.0));
    CHECKB("isunordered(nan,1)", isunordered(nan0, 1.0));
    CHECKB("!isunordered(1,2)", !isunordered(1.0, 2.0));
    /* the error-handling macros: C99 allows MATH_ERRNO (errno), MATH_ERREXCEPT (the flags), or both */
    CHECKB("math_errhandling has MATH_ERRNO or MATH_ERREXCEPT", (math_errhandling & (MATH_ERRNO | MATH_ERREXCEPT)) != 0);
    CHECKB("math_errhandling uses only those bits", (math_errhandling & ~(MATH_ERRNO | MATH_ERREXCEPT)) == 0);
    CHECKB("MATH_ERRNO and MATH_ERREXCEPT are distinct bits", (MATH_ERRNO & MATH_ERREXCEPT) == 0);
    /* float_t and double_t are at least float and double (7.12p4) */
    CHECKB("sizeof(float_t) >= sizeof(float)", sizeof(float_t) >= sizeof(float));
    CHECKB("sizeof(double_t) >= sizeof(double)", sizeof(double_t) >= sizeof(double));
    CHECKB("float_t holds 1.5", (float_t)1.5 == 1.5);
    CHECKB("double_t holds 2.5", (double_t)2.5 == 2.5);
    /* HUGE_VAL, HUGE_VALF, HUGE_VALL, INFINITY, NAN */
    CHECKB("HUGE_VAL == inf", HUGE_VAL == inf);
    CHECKB("HUGE_VAL is positive", 1 / HUGE_VAL == 0 && HUGE_VAL > 0);
    CHECKB("HUGE_VALF == inf", HUGE_VALF == inf);
    CHECKB("HUGE_VALL == inf", HUGE_VALL == inf);
    CHECKB("INFINITY == inf", INFINITY == inf);
    CHECKB("NAN != NAN", NAN != NAN);
    /* modf (7.12.6.12): the integral part and the fraction, with the sign of x */
    CHECKB("modf(-2.5,&ip) == -0.5", modf(-2.5, &ip) == -0.5 && ip == -2.0);
    CHECKB("modf(3,&ip) == +0", modf(3.0, &ip) == 0.0 && ip == 3.0);
    CHECKB("modf(inf,&ip) == +0", modf(inf, &ip) == 0.0 && ip == inf);
    { long double ipl; CHECKB("modfl(-2.5,&ipl)", modfl(-2.5L, &ipl) == -0.5L && ipl == -2.0L); }
    printf("test 13 macros: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
