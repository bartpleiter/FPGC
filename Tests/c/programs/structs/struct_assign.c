int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct S3 { char a, b, c; };
struct H { short x; char y; };
struct W { int a; short b; };
struct Big { int v[20]; char tail; };
struct Big b1, b2;
int main(void) {
    struct S3 s, t, u;
    struct H h1, h2;
    struct W w1, w2;
    struct Big *pb = &b2;
    int i;
    s.a = 1; s.b = 2; s.c = 3;
    u = t = s;
    t.b = 20;
    pr(t.a + t.b + t.c); pr(u.b); pr(s.b);
    h1.x = -300; h1.y = 7; h2 = h1; pr(h2.x); pr(h2.y);
    w1.a = 123456; w1.b = -2; w2 = w1; w1.a = 0; pr(w2.a); pr(w2.b);
    for (i = 0; i < 20; i++) b1.v[i] = i * 3;
    b1.tail = 99;
    *pb = b1;
    b1.v[5] = 0;
    pr(b2.v[5]); pr(b2.v[19]); pr(b2.tail); pr(sizeof b1);
    s = s;
    pr(s.c);
    pr((t = s).b);
    return b2.v[10];
}
