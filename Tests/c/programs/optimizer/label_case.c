/* a goto label directly before a case or default label (c-testsuite 00051's shape, there with
 * the case never taken): the case's statements must stay, also when the label is jumped to */
#include <stdio.h>

static int one(int x)
{
    switch (x) {
        {
            x = x * 10;
        foo:
        case 1:
            return x + 7;
        }
    }
    return 3;
}

static int two(int x)
{
    int n = 0;
    switch (x) {
    case 0:
        n += 1;
        goto bar;
    bar:
    case 2:
        n += 20;
        break;
    baz:
    default:
        n += 300;
        if (n < 1000)
            goto baz;
    }
    return n;
}

static int three(int x)
{
    int s = 0;
    while (x > 0) {
        switch (x & 3) {
        a:
        b:
        case 1:
            s += x;
            break;
        case 2:
            s += 2 * x;
            if (s & 1)
                goto a;
            break;
        c:
        default:
            s -= 1;
        }
        x--;
    }
    return s;
}

int main(void)
{
    int i;
    for (i = 0; i < 4; i++)
        printf("%d %d %d\n", one(i), two(i), three(i * 5));
    return 0;
}
