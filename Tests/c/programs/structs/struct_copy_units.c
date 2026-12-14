int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct C40 { char c[40]; };
struct H18 { short h[18]; };
struct W2 { int w[2]; };
struct C3 { char c[3]; };
int main(void) {
    struct C40 a, b;
    struct H18 h, k;
    struct W2 w, x;
    struct C3 s[4], t;
    int i, sum = 0;
    for (i = 0; i < 40; i++) a.c[i] = i;
    for (i = 0; i < 18; i++) h.h[i] = -i * 100;
    w.w[0] = 7; w.w[1] = -8;
    for (i = 0; i < 4; i++) { s[i].c[0] = i; s[i].c[1] = i * 2; s[i].c[2] = i * 3; }
    b = a; k = h; x = w; t = s[3]; s[0] = s[2];
    for (i = 0; i < 40; i++) sum += b.c[i];
    pr(sum); pr(k.h[17]); pr(k.h[1]); pr(x.w[0] + x.w[1]); pr(t.c[2]); pr(s[0].c[1]); pr(s[1].c[1]);
    pr(sizeof s); pr(sizeof k);
    return b.c[39];
}
