int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum Dir { UP, DOWN, LEFT, RIGHT } g_dir = LEFT, g2;
enum Dir turn(enum Dir d) { return d == RIGHT ? UP : d + 1; }
typedef enum { OFF, ON } Switch;
typedef enum Dir Dir;
int main(void) {
    enum Dir d = UP;
    Switch s = ON;
    Dir arr[4] = { RIGHT, LEFT, DOWN, UP };
    int i;
    enum { K = 3 } k = K;
    for (i = 0; i < 6; i++) { pr(d); d = turn(d); }
    pr(g_dir); pr(g2); pr(s); pr(arr[1]); pr(k); pr(sizeof arr);
    pr((enum Dir)2 == LEFT);
    pr(sizeof(Switch));
    return turn(RIGHT);
}
