#include <stdio.h>
/* 6.8.6.1p1 forbids only a jump from outside the scope of a variably modified identifier
 * into it. These jumps stay legal: back to before a VLA's declaration, out of its scope,
 * a case label whose VLA is in an inner block, and pointer arithmetic that 6.5.6 allows. */
int main(void) {
    int n = 3, i = 0, s = 0;
    int *p, *q;
again:
    {
        int a[n];
        int k;
        for (k = 0; k < n; k++)
            a[k] = k + i;
        s += a[n - 1];
        if (++i < 3)
            goto again; /* leaves the VLA's scope */
    }
    switch (n) {
    case 3: {
        int b[n];
        b[0] = 7;
        s += b[0];
        break;
    }
    default:
        break;
    }
    p = &s;
    q = p + 1;
    printf("%d %d %d\n", s, (int)(q - p), (int)(-(q - p)));
    if (s > 0)
        goto done; /* a forward jump that enters no VLA's scope */
    s = -1;
done:
    printf("done %d\n", s);
    return 0;
}
