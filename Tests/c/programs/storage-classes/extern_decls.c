int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
extern int g;
extern int arr[];
int t;
int t;
int u;
int u = 9;
static int s1;
extern int s1;
static int sf(int x);
int ef(int x);
extern int ef(int x);
int use_before(void) { return g + arr[2] + sf(1); }
int g = 40;
int arr[4] = { 1, 2, 3, 4 };
static int sf(int x) { return x * 100 + s1; }
int ef(int x) { return x + 1; }
int shadow(void) {
    int g = 1;
    { extern int g; return g + 2; }
}
int late(void) { extern int later; return later; }
int later = 77;
int main(void) {
    pr(use_before()); pr(t); pr(u); s1 = 3; pr(sf(2)); pr(ef(5)); pr(shadow()); pr(late());
    t = 4;
    { extern int t; pr(t); }
    return 0;
}
