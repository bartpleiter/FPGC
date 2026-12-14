/* calls through function pointers with values live, a table of them, a pointer returned */
#include <stdio.h>

typedef int (*op)(int, int);

/* unsigned arithmetic, converted back (gcc and b32cc wrap): no signed overflow */
static int add(int a, int b) { return (int)((unsigned)a + (unsigned)b); }
static int sub(int a, int b) { return (int)((unsigned)a - (unsigned)b); }
static int mul(int a, int b) { return (int)((unsigned)a * (unsigned)b); }
static int five(int a, int b, int c, int d, int e) { return (int)((unsigned)a - (unsigned)b + (unsigned)c - (unsigned)d + (unsigned)e); }

static op pick(int i)
{
    static const op table[3] = { add, sub, mul };
    return table[i % 3];
}

int main(void)
{
    int acc = 1, keep = 12345, i;
    int (*f5)(int, int, int, int, int) = five;
    for (i = 0; i < 20; i++)
        acc = pick(i)(acc, i + 1) ^ (keep >> (i % 5));
    acc = add(acc, f5(acc, keep, i, pick(1)(i, 3), pick(2)(acc & 7, 3)));
    printf("%d %d %d\n", acc, keep, i);
    return acc & 0x7f;
}
