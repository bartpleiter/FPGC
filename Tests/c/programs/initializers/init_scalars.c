int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
int gx = {3};
char *gp = {0};
_Bool gb = {5};
int main(void) {
    int x = {4};
    int *p = {&x};
    unsigned char c = {300};
    _Bool b = {0};
    pr(gx); pr(gp == 0); pr(gb); pr(x); pr(*p); pr(c); pr(b);
    return x;
}
