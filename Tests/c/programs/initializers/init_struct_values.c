int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }
struct P { int x, y; };
struct T { struct P p; int z; struct P q; };
struct P mk(int x, int y) { struct P p; p.x = x; p.y = y; return p; }
int main(void) {
    struct P a = {1, 2};
    struct T t = {a, 3, mk(4, 5)};
    struct T u = {.q = a, .p = {7}, .z = 8};
    struct P arr[3] = {a, mk(9, 10), [2] = t.q};
    pr(t.p.x); pr(t.p.y); pr(t.z); pr(t.q.x); pr(t.q.y);
    pr(u.p.x); pr(u.p.y); pr(u.z); pr(u.q.y);
    pr(arr[1].y); pr(arr[2].x);
    return arr[0].y;
}
