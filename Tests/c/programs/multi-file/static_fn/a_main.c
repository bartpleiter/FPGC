int putchar(int c);
static int helper(int x) { return x + 1; }
int b_call(int x);
void pr(int v) { if (v < 0) { putchar(45); v = -v; } if (v >= 10) pr(v / 10); putchar(48 + v % 10); }
int main(void) {
    pr(helper(4)); putchar(32);
    pr(b_call(4)); putchar(32);
    pr(helper(20)); putchar(10);
    return 0;
}
