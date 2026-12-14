int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x, y; };
int *gp = (int[]){ 10, 20, 30 };
struct P *ps = &(struct P){ 3, 4 };
const char *names[] = { (char[]){ "ab" }, "cd" };
int *mid = &((int[]){ 7, 8, 9 })[1];
int main(void) {
    pr(gp[0] + gp[2]); pr(ps->x + ps->y); pr(names[0][1]); pr(*mid);
    gp[1] = 5; ps->y = 40;
    pr(gp[1] + ps->y);
    return 0;
}
