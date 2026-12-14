#include <stdio.h>
int main(void) {
    int n = 0;
#if (-2) != -2
    n += 1000;
#endif
#if (-(2)) == -2 && -(-3) == 3 && ((-1)) < 0
    n += 1;
#endif
#if 0 && (1 / 0)
    n += 1000;
#endif
#if 1 || (1 % 0)
    n += 2;
#endif
#if 0 ? 1 / 0 : 4
    n += 4;
#endif
#if 1 ? 8 : 1 / 0
    n += 8;
#endif
#if 0 != (0 && (0 / 0))
    n += 1000;
#endif
#if (0 || (1 ? 1 : 1 / 0)) && !(0 && 5 % 0)
    n += 16;
#endif
    printf("%d\n", n);
    return 0;
}
