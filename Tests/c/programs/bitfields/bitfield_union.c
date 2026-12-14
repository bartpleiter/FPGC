int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
union U { unsigned lo : 8; unsigned all : 32; struct { unsigned a : 4, b : 4; } n; unsigned char bytes[4]; };
int main(void) {
    union U u;
    u.all = 0x12345678;
    pr(u.lo); pr(u.n.a); pr(u.n.b); pr(u.bytes[0]);
    u.lo = 0xff;
    pr(u.all == 0x123456ff);
    u.n.b = 0;
    pr(u.bytes[0]); pr(sizeof u);
    return u.n.a;
}
