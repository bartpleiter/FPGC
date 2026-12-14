int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct P { int x, y; };
struct S { int a[3]; int b; };
struct D { struct { struct { int c, d; } b; int e; } a; int f; };
int f(int k) { return k * k; }
int main(void) {
    int n = 3, i;
    struct P a1[3] = {[1].x = n, n + 1, f(n)};
    int a2[5] = {[3] = 1, 2, [1] = 7, 8};
    struct S s3 = {.a[1] = 5, 6, 7};
    int m4[2][3] = {1, 2, 3, n};
    int a10[] = {[5] = f(2), 2};
    struct S s11 = {{1, 2}, .b = 4, .a = {9}};
    struct D d13 = {.a.b.c = 1, n, 3, f(4)};
    struct P p = {n};
    struct P q = {.y = n * 2};
    for (i = 0; i < 3; i++) { pr(a1[i].x); pr(a1[i].y); }
    for (i = 0; i < 5; i++) pr(a2[i]);
    pr(s3.a[0]); pr(s3.a[1]); pr(s3.a[2]); pr(s3.b);
    for (i = 0; i < 6; i++) pr(m4[i / 3][i % 3]);
    pr(sizeof a10 / sizeof a10[0]); pr(a10[5]); pr(a10[6]); pr(a10[0]);
    pr(s11.a[0]); pr(s11.a[1]); pr(s11.a[2]); pr(s11.b);
    pr(d13.a.b.c); pr(d13.a.b.d); pr(d13.a.e); pr(d13.f);
    pr(p.x); pr(p.y); pr(q.x); pr(q.y);
    return a10[5];
}
