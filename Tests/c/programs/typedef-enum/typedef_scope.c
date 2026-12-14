int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef int T;
T g = 1;
int f(void) { return sizeof(T); }
int main(void) {
    T a = 5;
    {
        typedef char T;
        T b = 300;
        pr(b); pr(sizeof(T)); pr(f());
        {
            long T = 7;
            pr(T + a);
        }
        pr(sizeof(T));
    }
    {
        int T = 9;
        pr(T * 2);
    }
    pr(sizeof(T));
    return a + g;
}
