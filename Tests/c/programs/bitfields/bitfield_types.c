int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct T { _Bool b : 1; char c : 3; unsigned char uc : 5; short s : 9; unsigned short us : 7; long l : 20; unsigned long ul : 12; };
typedef unsigned Word;
enum E { E0, E1, E7 = 7 };
struct T2 { Word w : 6; enum E e : 3; signed int si : 2; };
int main(void) {
    struct T t;
    struct T2 t2;
    t.b = 5; t.c = 5; t.uc = 33; t.s = -300; t.us = 200; t.l = -500000; t.ul = 5000;
    pr(t.b); pr(t.c); pr(t.uc); pr(t.s); pr(t.us); pr(t.l); pr(t.ul);
    t.b = 0; pr(t.b); t.b = 2; pr(t.b);
    t2.w = 70; t2.e = E7; t2.si = 1;
    pr(t2.w); pr(t2.e); pr(t2.si); t2.si = 2; pr(t2.si);
    pr(sizeof t); pr(sizeof t2);
    return t.c;
}
