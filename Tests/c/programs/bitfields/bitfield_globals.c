int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct S { unsigned a : 3; int b : 7; unsigned c : 1; } gs, garr[4];
struct S *gp = &garr[1];
int main(void) {
    int i;
    pr(gs.a + gs.b + gs.c);
    for (i = 0; i < 4; i++) { garr[i].a = i * 3; garr[i].b = -i * 20; garr[i].c = i; }
    for (i = 0; i < 4; i++) { pr(garr[i].a); pr(garr[i].b); pr(garr[i].c); }
    gp->b += 100;
    pr(garr[1].b);
    gs = garr[3];
    pr(gs.a);
    return gs.b & 127;
}
