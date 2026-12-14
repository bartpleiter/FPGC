int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct A { int n; char c; int a[]; };
struct B { char c; char a[]; };
struct C { char c; int a[]; };
struct E { char c; short a[]; };
struct V { int len; short data[]; };
union Buf { struct V v; int raw[8]; };
int total(struct V *v) { int s = 0, i; for (i = 0; i < v->len; i++) s += v->data[i]; return s; }
int main(void) {
    union Buf u, w;
    struct A x = { 1, 2 }, y;
    int i;
    pr(sizeof(struct A)); pr(sizeof(struct B)); pr(sizeof(struct C)); pr(sizeof(struct E)); pr(sizeof(struct V));
    pr((int)((char *)x.a - (char *)&x)); pr((int)((char *)u.v.data - (char *)&u.v));
    u.v.len = 5;
    for (i = 0; i < 5; i++) u.v.data[i] = (short)(i * 10 - 7);
    pr(total(&u.v));
    w.raw[1] = 99;
    w.v = u.v;
    pr(w.v.len); pr(w.raw[1] == 99 || w.raw[1] == u.raw[1]);
    y = x;
    pr(y.n + y.c);
    return 0;
}
