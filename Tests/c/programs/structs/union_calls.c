int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
union U { int i; unsigned char b[4]; short h[2]; };
union U bswap(union U u) { union U r; r.b[0] = u.b[3]; r.b[1] = u.b[2]; r.b[2] = u.b[1]; r.b[3] = u.b[0]; return r; }
int low(union U u) { return u.b[0]; }
union U mk(int i) { union U u; u.i = i; return u; }
int main(void) {
    union U u = mk(0x01020304);
    pr(bswap(u).i == 0x04030201); pr(low(u)); pr(low(bswap(u))); pr(mk(-1).h[1]); pr(sizeof(union U));
    return bswap(mk(0x7f000000)).b[0];
}
