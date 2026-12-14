int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum Op { ADD, SUB, MUL, DIVI, NOPS };
int apply(enum Op op, int a, int b) {
    if (op == ADD) return a + b;
    if (op == SUB) return a - b;
    if (op == MUL) return a * b;
    return b ? a / b : 0;
}
int main(void) {
    int acc = 1;
    enum Op op;
    for (op = ADD; op < NOPS; op++) {
        acc = apply(op, acc + 5, 3);
        pr(acc);
    }
    pr(op); pr(NOPS);
    return acc;
}
