int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void copy(int *to, int *from, int count) {
    int n = (count + 3) / 4;
    switch (count % 4) {
    case 0: do { *to++ = *from++;
    case 3:      *to++ = *from++;
    case 2:      *to++ = *from++;
    case 1:      *to++ = *from++;
            } while (--n > 0);
    }
}
int f(int x) {
    int r = 0;
    switch (x) {
        { int k; case 1: k = 5; r = k; }
        if (x > 0) { case 2: r += 20; }
        while (r < 100) { case 3: r += 30; if (x == 3) break; }
    }
    return r;
}
int main(void) {
    int a[13], b[13], i, c;
    for (i = 0; i < 13; i++) { a[i] = i * i; b[i] = -1; }
    for (c = 1; c <= 13; c += 4) {
        copy(b, a, c);
        pr(b[c - 1]); pr(c == 13 || b[c] == -1);
    }
    pr(f(1)); pr(f(2)); pr(f(3)); pr(f(4));
    return 0;
}
