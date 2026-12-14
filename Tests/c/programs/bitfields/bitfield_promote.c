int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct U { unsigned u4 : 4; unsigned u31 : 31; unsigned long w : 32; };
struct V { unsigned full : 32; int s : 32; };
int main(void) {
    struct U u;
    struct V v;
    u.u4 = 0; u.u31 = 0; u.w = 0;
    v.full = 0; v.s = -1;
    pr(u.u4 - 1 < 0); pr(u.u31 - 1 < 0); pr(u.w - 1 < 0); pr(v.full - 1 < 0); pr(v.s < 0);
    u.u4 = 15;
    pr(u.u4 * 1000); pr(-u.u4); pr((u.u4 << 27) > 0);
    pr(sizeof(struct U)); pr(sizeof(struct V));
    return u.u4 > -1;
}
