int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct A { char c; int i; short s; };
struct B { char a; char b; char c; };
struct C { short s; char c; };
struct D { char c; struct A a; char d; };
struct E { int i; char c[5]; };
struct F { char c; short s[3]; char d; };
union U { char c; int i; short s[3]; };
union V { char c[5]; short s; };
struct G { char c; union U u; };
int off(char *base, char *m) { return m - base; }
int main(void) {
    struct A a; struct D d; struct E e; struct F f; struct G g;
    pr(sizeof(struct A)); pr(sizeof(struct B)); pr(sizeof(struct C)); pr(sizeof(struct D));
    pr(sizeof(struct E)); pr(sizeof(struct F)); pr(sizeof(union U)); pr(sizeof(union V)); pr(sizeof(struct G));
    pr(off((char *)&a, (char *)&a.i)); pr(off((char *)&a, (char *)&a.s));
    pr(off((char *)&d, (char *)&d.a)); pr(off((char *)&d, (char *)&d.a.s)); pr(off((char *)&d, (char *)&d.d));
    pr(off((char *)&e, (char *)&e.c[4]));
    pr(off((char *)&f, (char *)&f.s[2])); pr(off((char *)&f, (char *)&f.d));
    pr(off((char *)&g, (char *)&g.u)); pr(off((char *)&g, (char *)&g.u.s[1]));
    return sizeof(struct D);
}
