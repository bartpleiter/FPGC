#include <stdio.h>
static unsigned long long s1 = 1e19;
unsigned long long g2 = 18446744073709551615.0 / 1;
static unsigned long long arr[] = { 1.5e19, 9223372036854775808.0, 3.0 };
static long long sl = 9223372036854775807.0;
int main(void) {
    unsigned long long l = 1e19;
    printf("%llu %llu %llu\n", s1, g2, l);
    printf("%llu %llu %llu\n", arr[0], arr[1], arr[2]);
    printf("%lld\n", sl);
    switch (l) {
    case (unsigned long long)1e19: printf("case 1e19\n"); break;
    default: printf("default\n");
    }
    return 0;
}
