#include <stdio.h>
struct pt { float x, y; };
struct mix { char c; float f; double d; };
struct pt mk(float x, float y) { struct pt p; p.x = x; p.y = y; return p; }
struct pt add(struct pt a, struct pt b) { struct pt r; r.x = a.x + b.x; r.y = a.y + b.y; return r; }
struct mix mkmix(float f) { struct mix m; m.c = 'q'; m.f = f; m.d = f; return m; }
float dot(struct pt a, struct pt b) { return a.x * b.x + a.y * b.y; }
int main(void) {
    struct pt p = mk(0.1f, 0.2f);
    struct pt q = add(p, mk(0.7f, 16777216.0f));
    struct mix m = mkmix(0.3f);
    printf("r1 %.9g %.9g\n", (double)q.x, (double)q.y);
    printf("r2 %c %.9g %.17g\n", m.c, (double)m.f, m.d);
    printf("r3 %.9g\n", (double)dot(p, q));
    printf("r4 %d\n", (int)sizeof(struct mix));
    return 0;
}
