int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct Big { int v[30]; char c[7]; short s; };
int sum(int *a, int n) { int s = 0; while (n--) s += *a++; return s; }
int scramble(void) { int junk[100]; int i; for (i = 0; i < 100; i++) junk[i] = i * 7 + 1; return junk[99]; }
int main(void) {
    scramble();
    {
        int a[100] = {1, 2, [98] = 3};
        char c[50] = {'x'};
        short h[40] = {[39] = -1};
        struct Big b = {.s = 5};
        struct Big b2 = {{1}, "ab"};
        int i, cs = 0;
        for (i = 0; i < 50; i++) cs += c[i];
        pr(sum(a, 100)); pr(a[99]); pr(cs); pr(h[0] + h[39]);
        pr(sum(b.v, 30) + b.c[3] + b.s); pr(b2.v[0] + b2.v[29]); pr(b2.c[1]); pr(b2.c[2]);
        return a[98];
    }
}
