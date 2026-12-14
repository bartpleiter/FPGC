int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct P { int x, y; };
struct P a1[3] = {[1].x = 1, 2, 3};
int a2[5] = {[3] = 1, 2, [1] = 7, 8};
struct S { int a[3]; int b; } s3 = {.a[1] = 5, 6, 7};
int m4[2][3] = {1, 2, 3, 4};
struct T { struct P p; int z; } t5 = {1, 2, 3};
int a10[] = {[5] = 1, 2};
struct S s11 = {{1, 2}, .b = 4, .a = {9}};
struct P a12[] = {1, 2, [3].y = 4, 5};
struct D { struct { struct { int c, d; } b; int e; } a; int f; } d13 = {.a.b.c = 1, 2, 3, 4};
int a14[4] = {[0] = 1, [0] = 2, [2] = 3};
int main(void) {
    int i;
    for (i = 0; i < 3; i++) { pr(a1[i].x); pr(a1[i].y); }
    for (i = 0; i < 5; i++) pr(a2[i]);
    pr(s3.a[0]); pr(s3.a[1]); pr(s3.a[2]); pr(s3.b);
    for (i = 0; i < 6; i++) pr(m4[i / 3][i % 3]);
    pr(t5.p.x); pr(t5.p.y); pr(t5.z);
    pr(sizeof a10 / sizeof a10[0]); pr(a10[5]); pr(a10[6]); pr(a10[0]);
    pr(s11.a[0]); pr(s11.a[1]); pr(s11.a[2]); pr(s11.b);
    pr(sizeof a12 / sizeof a12[0]); pr(a12[0].x); pr(a12[0].y); pr(a12[3].y); pr(a12[4].x); pr(a12[4].y);
    pr(d13.a.b.c); pr(d13.a.b.d); pr(d13.a.e); pr(d13.f);
    for (i = 0; i < 4; i++) pr(a14[i]);
    return a2[1];
}
