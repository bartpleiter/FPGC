int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
union Word { unsigned int w; unsigned char b[4]; unsigned short h[2]; };
union Mixed { int i; char c; };
int main(void) {
    union Word u;
    union Mixed m;
    union Word *p = &u;
    u.w = 0x11223344;
    pr(u.b[0]); pr(u.b[3]); pr(u.h[0]); pr(u.h[1]);
    p->b[1] = 0xff;
    pr(u.w == 0x1122ff44);
    m.i = 0; m.c = -1;
    pr(m.i); pr(m.c);
    pr(sizeof u); pr(sizeof m);
    return u.b[2];
}
