int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int add(int a, int b) { return a + b; }
int sub(int a, int b) { return a - b; }
int mul(int a, int b) { return a * b; }
int (*ops[])(int, int) = { add, sub, mul, &add };
int (*const cops[2])(int, int) = { mul, sub };
struct Op { char name; int (*fn)(int, int); };
struct Op table[3] = { { 43, add }, { 45, sub }, { 42, mul } };
int (*gp)(int, int) = mul;
int main(void) {
    int i;
    int (*local[3])(int, int);
    struct Op *p = table;
    for (i = 0; i < 4; i++) pr(ops[i](7, 3));
    for (i = 0; i < 3; i++) { putchar(table[i].name); putchar(32); pr(table[i].fn(10, i)); }
    for (i = 0; i < 3; i++) local[i] = ops[2 - i];
    pr(local[0](4, 5) + local[1](4, 5) + local[2](4, 5));
    pr(p[1].fn(1, 2)); pr((p + 2)->fn(3, 3)); pr((*p->fn)(5, 5));
    pr(cops[0](6, 6)); pr(gp(2, 21));
    pr(sizeof ops / sizeof ops[0]);
    return ops[3](20, 22);
}
