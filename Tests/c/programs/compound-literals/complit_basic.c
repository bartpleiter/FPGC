int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x, y; };
int len(struct P p) { return p.x * p.x + p.y * p.y; }
int sum(const int *a, int n) { int s = 0; while (n--) s += *a++; return s; }
int main(void) {
    int *p = (int[]){ 1, 2, 3 };
    struct P *q = &(struct P){ 5, 6 };
    int i, t = 0;
    char *s = (char[]){ "abc" };
    pr(p[0] + p[1] + p[2]); pr(q->x * q->y); pr(len((struct P){ 3, 4 })); pr(sum((int[]){ 10, 20, 30, 40 }, 4));
    pr(sizeof (int[]){ 1, 2, 3 }); pr((int){ 42 }); pr(((struct P){ .y = 9 }).y);
    p[1] = 20; pr(p[1]);
    (struct P){ 1, 1 }.x;
    for (i = 0; i < 3; i++) {
        int *r = (int[2]){ i };
        t += r[0] + r[1];
        r[1] = 100;
    }
    pr(t);
    s[1] = 66; pr(s[0] + s[1] + s[2]);
    q->y = (int){ 7 } + (struct P){ 1, 2 }.y;
    pr(q->y);
    return 0;
}
