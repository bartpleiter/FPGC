int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
volatile int vg = 3;
const volatile int cvg = 4;
int sum(volatile int *p, int n) { int s = 0; while (n--) s += *p++; return s; }
int main(void) {
    volatile int v = 10;
    volatile unsigned char vc = 200;
    int a[3] = { 1, 2, 3 };
    volatile int *vp = a;
    int *volatile pv = &a[2];
    int i;
    for (i = 0; i < 5; i++) v += i;
    vc += 100;
    vp[1] = 7;
    *pv += 1;
    vg = vg * vg;
    pr(v); pr(vc); pr(sum(a, 3)); pr(vg + cvg); pr(*pv);
    return v;
}
