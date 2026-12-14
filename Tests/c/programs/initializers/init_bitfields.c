int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct F { unsigned a : 3; int b : 5; char c; unsigned d : 9; _Bool e : 1; };
struct F g1 = {5, -3, 'x', 300, 1};
struct F g2 = {.d = 511, .b = 15};
struct F g3[2] = {{1, 2, 3, 4, 0}, {.e = 1, .a = 9}};
int main(void) {
    struct F l1 = {7, -16, 'y', 1000, 2};
    struct F l2 = {.c = 'z', .b = -1};
    pr(g1.a); pr(g1.b); pr(g1.c); pr(g1.d); pr(g1.e);
    pr(g2.a); pr(g2.b); pr(g2.d); pr(g3[1].a); pr(g3[1].e); pr(g3[0].d);
    pr(l1.a); pr(l1.b); pr(l1.d); pr(l1.e); pr(l2.a); pr(l2.b); pr(l2.c); pr(l2.d);
    return sizeof(struct F);
}
