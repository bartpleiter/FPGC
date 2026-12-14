#include <stdio.h>
#include <stdlib.h>
int main(void) {
    const char *in[] = {"0x", "0xg", "0x.p1", "0x1p", "0x1p+", "0X1P3z", "00x1"};
    char *end;
    int i, n = sizeof in / sizeof in[0];
    for (i = 0; i < n; i++) {
        double d = strtod(in[i], &end);
        printf("%s -> %g %d\n", in[i], d, (int)(end - in[i]));
    }
    return 0;
}
