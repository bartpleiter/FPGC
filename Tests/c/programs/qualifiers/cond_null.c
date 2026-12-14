int putchar(int);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct N { int v; struct N *next; };
int g = 5;
int *pick(int c) { return c ? &g : 0; }
int main(void) {
    struct N n[3];
    struct N *p;
    const int *cp;
    int i;
    int x = 7;
    int *q;
    for (i = 0; i < 3; i++) { n[i].v = i * 10 + 1; n[i].next = i < 2 ? &n[i + 1] : 0; }
    i = 0;
    for (p = n; p; p = p->next) i += p->v;
    pr(i);
    q = x > 3 ? 0 : &x;
    pr(q == 0);
    q = x < 3 ? 0 : &x;
    pr(*q);
    cp = x ? &x : 0;
    pr(*cp);
    pr(pick(1) == &g);
    pr(pick(0) == 0);
    pr(*(x ? &x : 0) + 1);
    return 0;
}
