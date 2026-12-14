#include <stdio.h>
int main(void) {
    int n = -1, m = -1;
    signed char hh = -1;
    short h = -1;
    long l = -1;
    long long ll = -1;
    printf("abc%n def%n\n", &n, &m); printf("[%d %d]\n", n, m);
    printf("%5d%hhn|%hn|%ln|%lln\n", 1, &hh, &h, &l, &ll); printf("[%d %d %ld %lld]\n", hh, h, l, ll);
    printf("%n", &n); printf("[%d]\n", n);
    printf("[%p] [%10p] [%-10p|]\n", (void *)0, (void *)0, (void *)0);
    printf("[%p] [%p] [%12p] [%-12p|]\n", (void *)0x1234, (void *)0xdeadbeef, (void *)0x10, (void *)0xabc);
    return 0;
}
