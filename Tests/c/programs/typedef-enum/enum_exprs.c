int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum { ONE = 1, TWO = ONE * 2, FOUR = TWO << 1, BIG = 0x7fffffff, LAST = -1 };
enum Bits { F0 = 1 << 0, F1 = 1 << 1, F2 = 1 << 2, ALL = F0 | F1 | F2, };
int arr[FOUR + TWO];
int g = ALL * 3;
int main(void) {
    int t[ALL];
    int i;
    for (i = 0; i < ALL; i++) t[i] = i * FOUR;
    pr(sizeof arr / sizeof arr[0]); pr(sizeof t); pr(g); pr(t[ALL - 1]);
    pr(BIG); pr(LAST); pr(LAST < 0); pr(ONE - 2 < 0);
    pr((F1 | F2) & ~F1);
    return ALL;
}
