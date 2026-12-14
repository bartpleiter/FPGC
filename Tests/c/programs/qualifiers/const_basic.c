int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
const int ci = 12;
const char msg[] = "const";
const char *const names[2] = { "ab", "cd" };
const int tbl[3] = { 7, 8, 9 };
int g = 3;
int * const gp = &g;
int sum(const int *p, int n) { int s = 0; while (n--) s += *p++; return s; }
int first(const int a[]) { return a[0]; }
int byval(const int x) { int y = x; y++; return y; }
typedef const int CI;
int main(void) {
    const int k = ci * 2;
    int a[4] = { 1, 2, 3, 4 };
    const int *cp = a;
    int *const pc = &a[1];
    const int *const cpc = &a[2];
    CI c2 = 5;
    const CI c3 = 6;
    int *back = (int *)cp;
    const int *pick;
    int i;
    *pc = 20;
    cp++;
    back[3] = 40;
    pr(k); pr(*cp); pr(*pc); pr(*cpc); pr(c2 + c3); pr(sum(a, 4)); pr(first(tbl)); pr(byval(ci));
    pick = k > 10 ? cp : a;
    pr(*pick);
    pick = (const int *)0;
    pr(pick == 0);
    for (i = 0; msg[i]; i++) putchar(msg[i]);
    putchar(10);
    *gp = 9;
    pr(g); pr(sizeof msg); pr(tbl[2]); pr(names[1][1]);
    return 0;
}
