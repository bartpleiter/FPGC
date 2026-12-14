#include <stdio.h>
union u { float f; unsigned bits; };
int main(void) {
    union u a;
    a.f = 1.00000005960464477539062500001f;
    printf("%08x\n", a.bits);
    a.f = 1.00000005960464477539062499999f;
    printf("%08x\n", a.bits);
    return 0;
}
