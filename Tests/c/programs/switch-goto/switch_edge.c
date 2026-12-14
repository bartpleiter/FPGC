int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int calls;
int next(void) { return ++calls; }
int g(int x) {
    switch (x) { }
    switch (x) default: return 40 + x;
}
int h(int x) {
    switch (x) { default: x += 100; case 1: x += 1; break; case 2: x += 2; }
    return x;
}
int nodef(int x) { int r = 3; switch (x) { case 5: r = 4; } return r; }
int main(void) {
    int s = 0;
    switch (next() + next()) { case 3: s = 1; break; case 5: s = 2; break; }
    pr(s); pr(calls);
    switch (sizeof(int) * 2) { case sizeof(char): s = 9; break; case (int)8L: s = 8; break; }
    pr(s);
    pr(g(1)); pr(h(0)); pr(h(1)); pr(h(2)); pr(nodef(5)); pr(nodef(6));
    switch (s) case 8: s = 88;
    pr(s);
    return 0;
}
