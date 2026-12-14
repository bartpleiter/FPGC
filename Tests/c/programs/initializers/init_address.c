int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct In { int v[4]; char *name; };
struct Out { int k; struct In in[3]; } g = { 1, { {{1, 2, 3, 4}, "a"}, {{5, 6, 7, 8}, "b"}, {.name = "c"} } };
int *p1 = &g.in[1].v[2];
int *p2 = g.in[0].v + 3;
struct In *p3 = &g.in[2];
char **p4 = &g.in[1].name;
int *p5 = &g.k;
struct Ptrs { int *a; char *s; struct Out *o; } ptrs = { &g.in[0].v[1], "lit" + 1, &g };
struct Ptrs table[2] = { {g.in[2].v - 0, 0, 0}, {.o = &g, .a = &g.in[1].v[3] - 1} };
int main(void) {
    pr(*p1); pr(*p2); pr(p3->name[0]); pr((*p4)[0]); pr(*p5);
    pr(*ptrs.a); prs(ptrs.s); pr(ptrs.o->in[1].v[0]);
    pr(table[0].a == &g.in[2].v[0]); pr(*table[1].a); pr(table[1].o == &g); pr(table[0].s == 0);
    return *p1;
}
