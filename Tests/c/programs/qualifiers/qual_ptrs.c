int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int g = 1;
int deref(const volatile int *p) { return *p; }
int main(void) {
    int a = 5;
    int *p = &a;
    const int *cp = p;
    volatile int *vp = p;
    const volatile int *cvp = cp;
    int *const *ppc = &p;
    const int **ppx;
    void *v = p;
    const void *cv = cp;
    const int *back = cv;
    ppx = &cp;
    **ppc = 6;
    pr(*cp + *vp + *cvp); pr(deref(&a)); pr(deref(&g)); pr(**ppx); pr(*back);
    pr(cp == p); pr(cv == v);
    return 0;
}
