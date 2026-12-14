#include <stdio.h>
/* C99 6.7.8p10,p19: when a designator switches the active member of a union, the bits of the
   previously initialized member are not part of the new member's value; gcc zeroes them.
   b32cc kept the stale bits of the bit-field m2.m1. */
typedef struct s3 { signed int m0 : 15; int m1 : 26; } T3;
typedef union u6 { T3 m2; int m1[2]; } U2;
static U2 b = { .m2.m1 = 5, .m1 = {0, 0}, .m2.m0 = 1 };
int main(void) {
    printf("b %d %d\n", b.m2.m0, b.m2.m1);
    return 0;
}
