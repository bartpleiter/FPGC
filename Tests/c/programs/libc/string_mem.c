#include <stdio.h>
#include <string.h>
#include "inc/pr.h"
int main(void) {
    char a[32], b[32];
    int i;
    unsigned char u1[4] = { 1, 200, 3, 4 }, u2[4] = { 1, 100, 3, 4 };
    for (i = 0; i < 32; i++) a[i] = (char)('a' + i % 26);
    pr(memcpy(b, a, 32) == b); pr(memcmp(a, b, 32) == 0); nl();
    memmove(a + 4, a, 10); for (i = 0; i < 16; i++) putchar(a[i]); nl();
    memmove(a, a + 6, 10); for (i = 0; i < 16; i++) putchar(a[i]); nl();
    pr(memset(a, 'x', 5) == a); for (i = 0; i < 8; i++) putchar(a[i]); nl();
    memset(a, 0x1FF, 3); pr(a[0] == (char)0xFF); pr(a[3]); nl();
    sign(memcmp(u1, u2, 4)); sign(memcmp(u2, u1, 4)); sign(memcmp(u1, u2, 1)); sign(memcmp(u1, u2, 0)); nl();
    pr((char *)memchr(b, 'e', 32) - b); pr(memchr(b, 'e', 4) == NULL); pr((char *)memchr(b, 'z', 32) - b); nl();
    b[5] = (char)200; pr((char *)memchr(b, 200, 32) - b); pr((char *)memchr(b, 200 + 256, 32) - b); nl();
    return 0;
}
