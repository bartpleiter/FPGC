int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum E { A, B, C };
enum S { X = -1, Y, Z };
int main(void) {
    enum E e = A;
    enum S s = X;
    unsigned big = 3000000000u;
    pr(e > -1); pr(s > -1); pr(s < 0);
    e = e - 1;
    pr(e > 1000); pr(e / 2 > 0); pr(s / 2);
    pr((e = 4000000000u) > 3000000000u);
    pr(big > e);
    pr(A - 1 < 0);
    return e == 4000000000u;
}
