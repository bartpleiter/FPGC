int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct Point { int x; int y; };
struct Point origin;
int main(void) {
    struct Point p;
    struct Point *q = &p;
    p.x = 3; p.y = 4;
    q->x += 10;
    pr(p.x); pr(p.y); pr(q->y * 2); pr(sizeof p); pr(sizeof(struct Point));
    pr(origin.x + origin.y);
    origin.y = -5;
    pr(origin.y);
    p.y++; --q->x; q->y <<= 2;
    pr(p.x); pr(p.y);
    return p.x + p.y;
}
