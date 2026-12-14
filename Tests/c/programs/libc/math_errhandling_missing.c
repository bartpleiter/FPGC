#include <math.h>
#include <stdio.h>
int main(void) {
#ifdef math_errhandling
    printf("%d\n", (math_errhandling & MATH_ERRNO) != 0);
#else
    printf("no math_errhandling\n");
#endif
    return 0;
}
