int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
union U { int i; char c[4]; short s; };
union U g1 = {0x01020304};
union U g2 = {.c = {1, 2}};
union U g3 = {.s = -2};
struct W { char tag; union U u; int after; } gw = {1, {.c = {5, 6, 7, 8}}, 9};
struct W gw2 = {.u.s = 300, .after = 4};
int main(void) {
    union U l1 = {7};
    union U l2 = {.c = {9, 8, 7}};
    struct W lw = {2, .u.c[2] = 3, 4};
    pr(g1.c[0]); pr(g2.i); pr(g3.i); pr(gw.u.i == 0x08070605); pr(gw.after); pr(gw2.u.s); pr(gw2.after); pr(gw2.tag);
    pr(l1.i); pr(l2.c[2]); pr(l2.c[3]); pr(lw.u.c[2]); pr(lw.u.c[3]); pr(lw.u.c[0]); pr(lw.after);
    return g2.c[1];
}
