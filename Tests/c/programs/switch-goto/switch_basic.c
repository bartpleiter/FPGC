int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int kind(int x) {
    int r = 0;
    switch (x) {
    case 0: r = 10; break;
    case 1: r = 20;
    case 2: r += 5; break;
    case 7: case 8: case 9: r = 79; break;
    default: r = -1;
    }
    return r;
}
int main(void) {
    int i;
    for (i = -1; i < 11; i++) pr(kind(i));
    return kind(8);
}
