int putchar(int c);
int tent;
int table[3];
static int local_t;
void set_tent(int v);
void pr(int v) { if (v < 0) { putchar(45); v = -v; } if (v >= 10) pr(v / 10); putchar(48 + v % 10); }
int main(void) {
    pr(tent); putchar(32);
    set_tent(42);
    pr(tent); putchar(32);
    pr(table[2] + sizeof table / sizeof table[0]); putchar(10);
    return 0;
}
