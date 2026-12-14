/* <float.h> in b32cc/include. The native side gets glibc's -m32 <float.h>; float and
 * double values agree (IEEE, like b32p4), so the test asserts only those, plus values
 * that hold in any case. */
#include <float.h>
int main(void) {
    float f;
    double d;
    if (FLT_RADIX != 2) return 1;
    if (FLT_MANT_DIG != 24 || DBL_MANT_DIG != 53) return 2;
    if (FLT_DIG != 6 || DBL_DIG != 15) return 3;
    f = 1.0F;
    d = 1.0;
    if (f + FLT_EPSILON == f) return 4;
    if (d + DBL_EPSILON == d) return 5;
    if (DBL_MAX + 1.0 <= DBL_MAX) return 6;
    if (FLT_MIN <= 0.0F || FLT_MAX <= FLT_MIN) return 7;
    if (DBL_MIN <= 0.0 || DBL_MAX <= DBL_MIN) return 8;
    if (DBL_MIN_EXP > -1021 || DBL_MIN_EXP < -1021) return 9;
    return 0;
}