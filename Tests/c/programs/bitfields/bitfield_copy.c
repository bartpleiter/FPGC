int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { unsigned r : 5, g : 6, b : 5; short alpha; };
struct P g;
struct P mix(struct P x, struct P y) { struct P z; z.r = (x.r + y.r) / 2; z.g = (x.g + y.g) / 2; z.b = (x.b + y.b) / 2; z.alpha = x.alpha - y.alpha; return z; }
unsigned pack(struct P p) { return p.r << 11 | p.g << 5 | p.b; }
int main(void) {
    struct P a, b, c, arr[3];
    a.r = 31; a.g = 63; a.b = 0; a.alpha = 10;
    b.r = 1; b.g = 1; b.b = 31; b.alpha = 4;
    c = mix(a, b);
    pr(c.r); pr(c.g); pr(c.b); pr(c.alpha); pr(pack(c)); pr(pack(a));
    g = a; arr[2] = g; arr[2].g = 7;
    pr(g.g); pr(arr[2].g); pr(pack(arr[2]));
    pr(sizeof(struct P));
    return pack(mix(arr[2], b)) & 255;
}
