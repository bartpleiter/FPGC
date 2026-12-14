int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum E { A = 1, B = 2 };
int f(enum E e) { return e * 10; }
int main(void) {
    enum E x = B;
    pr(f(x)); pr(f(A));
    {
        enum E { A = 7, C };
        enum E y = C;
        pr(A); pr(y); pr(sizeof(enum E));
        {
            int A = 100;
            pr(A + B);
        }
    }
    pr(A);
    {
        enum { A = 50 };
        enum E z = A;
        pr(z);
    }
    return A + B;
}
