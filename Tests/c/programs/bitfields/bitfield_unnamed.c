int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct A { char c; int : 0; char d; };
struct B { char a : 3; char : 0; char b : 3; };
struct C { int x : 5; int : 7; int y : 5; };
struct D { char c; int : 4; char d; };
struct E { short a : 4; int : 0; short b; };
union W { struct C c; unsigned int w; };
int main(void) {
    union W w;
    pr(sizeof(struct A)); pr(sizeof(struct B)); pr(sizeof(struct C)); pr(sizeof(struct D)); pr(sizeof(struct E));
    w.w = 0; w.c.x = -1; w.c.y = 3;
    pr(w.w == (31u | 3u << 12));
    return sizeof(struct A);
}
