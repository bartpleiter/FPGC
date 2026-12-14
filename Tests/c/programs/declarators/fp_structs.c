int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct Shape { int w, h; int (*area)(struct Shape *); };
int rect(struct Shape *s) { return s->w * s->h; }
int tri(struct Shape *s) { return s->w * s->h / 2; }
struct Node { int v; struct Node *next; void (*visit)(struct Node *); };
int total;
void count(struct Node *n) { total += n->v; }
void dbl(struct Node *n) { total += 2 * n->v; }
int main(void) {
    struct Shape shapes[3] = { { 3, 4, rect }, { 3, 4, tri }, { .area = rect, .w = 5, .h = 5 } };
    struct Node c = { 3, 0, count }, b = { 2, &c, dbl }, a = { 1, &b, count };
    struct Node *p;
    int i;
    for (i = 0; i < 3; i++) pr(shapes[i].area(&shapes[i]));
    for (p = &a; p; p = p->next) p->visit(p);
    pr(total);
    shapes[0].area = tri;
    pr((*shapes[0].area)(shapes));
    return 0;
}
