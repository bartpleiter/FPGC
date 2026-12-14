int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct C { unsigned n : 4; int s : 6; unsigned flag : 1; };
int main(void) {
    struct C c;
    struct C *p = &c;
    int i, x;
    c.n = 0; c.s = 0; c.flag = 0;
    for (i = 0; i < 20; i++) c.n++;
    pr(c.n);
    for (i = 0; i < 40; i++) p->s--;
    pr(c.s);
    c.n += 9; pr(c.n);
    c.n *= 3; pr(c.n);
    c.s ^= 63; pr(c.s);
    c.s *= 4; pr(c.s);
    x = c.n++; pr(x); pr(c.n);
    x = --p->s; pr(x);
    x = (c.flag += 3); pr(x);
    c.flag = !c.flag; pr(c.flag);
    pr(c.n ? c.s : -c.s);
    return c.n + c.s;
}
