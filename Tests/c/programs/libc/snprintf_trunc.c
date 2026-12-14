#include <stdio.h>
#include <string.h>
static void show(const char *b, int n) { int i; putchar('['); for (i = 0; i < n; i++) putchar(b[i] ? b[i] : '0'); putchar(']'); }
int main(void) {
    char b[16];
    int r, n;
    for (n = 0; n <= 8; n += 2) {
        memset(b, '#', sizeof b);
        r = snprintf(b, (size_t)n, "%d-%s", 12345, "abc");
        printf("%d %d ", n, r); show(b, 10); printf("\n");
    }
    printf("%d\n", snprintf(NULL, 0, "%lld %s %c", -1234567890123LL, "four", 'x'));
    memset(b, '#', sizeof b);
    r = sprintf(b, "%x|%5s", 255u, "ab"); printf("%d ", r); show(b, 12); printf("\n");
    r = sprintf(b, "%s", ""); printf("%d %d\n", r, b[0]);
    r = snprintf(b, sizeof b, "%s%s%s%s", "aaaa", "bbbb", "cccc", "dddd"); printf("%d %s %d\n", r, b, (int)strlen(b));
    r = snprintf(b, 1, "xyz"); printf("%d %d\n", r, b[0]);
    return 0;
}
