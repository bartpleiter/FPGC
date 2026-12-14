int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef struct { int x, y; } Vec;
typedef struct Pair Pair;
struct Pair { Vec a, b; };
typedef union { int i; char c; } IC;
typedef Vec *VecP;
int dot(VecP p, VecP q) { return p->x * q->x + p->y * q->y; }
int main(void) {
    Pair pr1;
    Vec v;
    IC ic;
    pr1.a.x = 2; pr1.a.y = 3; pr1.b.x = 4; pr1.b.y = 5;
    v = pr1.b;
    pr(dot(&pr1.a, &v)); pr(sizeof(Pair)); pr(sizeof(Vec));
    ic.i = 258;
    pr(ic.c);
    return dot(&v, &v);
}
