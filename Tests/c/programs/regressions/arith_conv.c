int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int main(void) {
    int i = 7;
    double b1 = i;
    double b2 = 7;
    pr((int)b1);
    pr((int)b2);
    float f = 3;
    double d = f;
    pr((int)d);
    double e = 7 / 2.0;
    pr((int)(e + 0.5));
    double g = i / 2.0;
    pr((int)(g + 0.5));
    pr((int)(b1 - b2));
    return 0;
}
