#include <float.h>
#include <stdio.h>
int main(void) {
    printf("%d %d %d\n", FLT_MIN_EXP, FLT_MAX_EXP, FLT_RADIX);
    printf("%d %d\n", DBL_MIN_EXP, DBL_MAX_EXP);
    return 0;
}
