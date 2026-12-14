int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int main(void) {
    double a = .867;
    double b = -.867 * 3.0;
    double c = .5e2;
    pr((int)(a * 1000.0));
    pr((int)(b * 1000.0));
    pr((int)c);
    return 0;
}