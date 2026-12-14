/* remainder and remquo (C99 7.12.10.2, 7.12.10.3), in their double, float and long
   double forms. Exact: the remainder x - n*y is exactly representable, so the checks are ==.
   Values pass through a double (see 01_round.c). n is the integral value nearest to x/y, a halfway case going to the even n (7.12.10.2).
   remquo also gives the quotient's sign (that of x/y) and at least its three low-order bits
   (7.12.10.3): quo % 8 == -2 for a quotient -10 or -2 (C99's % takes the sign of its left side).
   Printed: FAIL lines, one per wrong result. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)
#define CHECKQ(name, got, want) do { if ((got) != (want)) { \
    printf("FAIL %s: got %d, want %d\n", name, (int)(got), (int)(want)); bad++; } } while (0)

int main(void) {
    int q;
    /* 7/4 = 1.75 -> n = 2; 5/2 = 2.5 -> n = 2 (even); 1.5/1 -> n = 2; 2.5/1 -> n = 2 */
    CHECK("remainder(7,4)", remainder(7.0, 4.0), -1.0);
    CHECK("remainder(5,2)", remainder(5.0, 2.0), 1.0);
    CHECK("remainder(-5,2)", remainder(-5.0, 2.0), -1.0);
    CHECK("remainder(1.5,1)", remainder(1.5, 1.0), -0.5);
    CHECK("remainder(2.5,1)", remainder(2.5, 1.0), 0.5);
    CHECK("remainder(1e17,3)", remainder(1e17, 3.0), 1.0);
    CHECK("remainder(3s,2s)", remainder(3 * 4.9406564584124654e-324, 2 * 4.9406564584124654e-324),
          -4.9406564584124654e-324);
    CHECK("remainder(x,inf)", remainder(-3.5, 1.0 / 0.0), -3.5);
    CHECK("1/remainder(4,1)", 1 / remainder(4.0, 1.0), 1.0 / 0.0);     /* an exact zero keeps x's sign */
    CHECK("1/remainder(-4,1)", 1 / remainder(-4.0, 1.0), -1.0 / 0.0);
    /* remquo: the quotient n with its sign and its low three bits */
    CHECK("remquo(7,4) rem", remquo(7.0, 4.0, &q), -1.0);
    CHECKQ("remquo(7,4) quo % 8", q % 8, 2);
    CHECK("remquo(29,3) rem", remquo(29.0, 3.0, &q), -1.0);
    CHECKQ("remquo(29,3) quo % 8", q % 8, 2);
    CHECK("remquo(-29,3) rem", remquo(-29.0, 3.0, &q), 1.0);
    CHECKQ("remquo(-29,3) quo % 8", q % 8, -2);
    CHECK("remquo(-7,4) rem", remquo(-7.0, 4.0, &q), 1.0);
    CHECKQ("remquo(-7,4) quo % 8", q % 8, -2);
    CHECK("remquo(10,4) rem", remquo(10.0, 4.0, &q), 2.0);
    CHECKQ("remquo(10,4) quo % 8", q % 8, 2);
    CHECK("remquo(4,1) rem", remquo(4.0, 1.0, &q), 0.0);
    CHECKQ("remquo(4,1) quo % 8", q % 8, 4);
    /* float forms */
    CHECK("remainderf(7,4)", remainderf(7.0f, 4.0f), -1.0f);
    CHECK("remainderf(2.5,1)", remainderf(2.5f, 1.0f), 0.5f);
    CHECK("remquof(7,4) rem", remquof(7.0f, 4.0f, &q), -1.0f);
    CHECKQ("remquof(7,4) quo % 8", q % 8, 2);
    CHECK("remquof(-29,3) rem", remquof(-29.0f, 3.0f, &q), 1.0f);
    CHECKQ("remquof(-29,3) quo % 8", q % 8, -2);
    /* long double forms */
    CHECK("remainderl(7,4)", remainderl(7.0L, 4.0L), -1.0L);
    CHECK("remainderl(1.5,1)", remainderl(1.5L, 1.0L), -0.5L);
    CHECK("remquol(7,4) rem", remquol(7.0L, 4.0L, &q), -1.0L);
    CHECKQ("remquol(7,4) quo % 8", q % 8, 2);
    CHECK("remquol(-29,3) rem", remquol(-29.0L, 3.0L, &q), 1.0L);
    CHECKQ("remquol(-29,3) quo % 8", q % 8, -2);
    printf("test 02 remainder: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
