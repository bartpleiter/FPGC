int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct F { unsigned a : 3; int b : 5; unsigned c : 8; int d : 16; };
int main(void) {
    struct F f;
    int x;
    f.a = 5; f.b = -3; f.c = 200; f.d = -1000;
    pr(f.a); pr(f.b); pr(f.c); pr(f.d); pr(sizeof f);
    f.a = 9; f.b = 17; f.c = 257; f.d = 40000;
    pr(f.a); pr(f.b); pr(f.c); pr(f.d);
    x = (f.a = 15);
    pr(x);
    x = (f.b = 31);
    pr(x);
    pr(f.a + f.b + f.c);
    return f.a;
}
