int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int g[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
int (*rowp)[3] = g;
int *ptrs[3];
int (*pick(int i))[3] { return &g[i]; }
typedef int (*Fn)(int);
int inc(int x) { return x + 1; }
Fn get(void) { return inc; }
int (*(*getter)(void))(int) = get;
int main(void) {
    int a = 1, b = 2, c = 3;
    int (*pa)[3] = &g[1];
    int *(*pp)[3] = &ptrs;
    int ((x)) = 40;
    int (y)[2] = { 5, 6 };
    ptrs[0] = &a; ptrs[1] = &b; ptrs[2] = &c;
    pr((*pa)[2]); pr(rowp[1][0]); pr(*(*pp)[2]); pr((*pick(0))[1]); pr(pick(1)[0][2]);
    pr(getter()(41)); pr((*getter)()(1)); pr(x + y[1]);
    pr(sizeof(int (*)[3])); pr(sizeof(int *[3])); pr(sizeof(int (*)(int))); pr(sizeof(int [2][3]));
    pr(sizeof(Fn[4])); pr(sizeof *pa); pr(sizeof **pp);
    pr(((int (*)[3])g)[1][1]);
    return 0;
}
