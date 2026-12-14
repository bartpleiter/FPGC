#include <stdio.h>
static unsigned long long x = (unsigned long long)1.25e19 + 1;
int main(void) {
    printf("%llu\n", x);
    return 0;
}
