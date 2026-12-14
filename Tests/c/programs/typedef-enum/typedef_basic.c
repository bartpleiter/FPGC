int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef int I;
typedef unsigned char U8;
typedef short S, *SP;
typedef long L;
I add(I a, I b) { return a + b; }
U8 low(I x) { return x; }
int main(void) {
    I x = 40;
    U8 c = 300;
    S s = -7;
    SP p = &s;
    L l = add(x, 2);
    pr(x); pr(c); pr(*p); pr(l); pr(low(511));
    pr(sizeof(U8)); pr(sizeof(S)); pr(sizeof(SP)); pr(sizeof(I));
    return add(1, 2);
}
