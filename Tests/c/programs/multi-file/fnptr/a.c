int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef int (*op_t)(int, int);
extern op_t ops[3];
op_t pick(int i);
int apply(op_t f, int a, int b) { return f(a, b); }
int main(void) {
    int i;
    for (i = 0; i < 3; i++) pr(apply(ops[i], 12, 4));
    pr(pick(1)(9, 3));
    return pick(2)(2, 3);
}
