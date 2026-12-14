#include <stdio.h>
int main(void) {
    int r;
    r = printf("abc\n"); printf("%d\n", r);
    r = printf(""); printf("%d\n", r);
    r = printf("%10d|%s\n", 5, "xyz"); printf("%d\n", r);
    r = printf("%c", 0); printf(" %d\n", r);
    r = printf("%.0d", 0); printf("%d\n", r);
    r = printf("%lld\n", 1LL << 62); printf("%d\n", r);
    return 0;
}
