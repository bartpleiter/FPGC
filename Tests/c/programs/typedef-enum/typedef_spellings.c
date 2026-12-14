int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int typedef I;
unsigned typedef short US;
typedef I J;
typedef J *JP, **JPP;
int main(void) {
    I a = 3;
    J b = 4;
    JP p = &a;
    JPP pp = &p;
    US u = 65537;
    **pp = 11;
    pr(a); pr(b); pr(u); pr(sizeof(JPP));
    for (J i = 0; i < 3; i++) pr(i);
    return 0;
}
