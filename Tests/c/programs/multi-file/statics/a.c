int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
static int count = 100;
static int helper(int x) { return x + count; }
int b_value(void);
int b_helper(int x);
int main(void) {
    pr(helper(1)); pr(b_helper(1)); pr(b_value()); count++; pr(helper(0)); pr(b_value());
    return count - 100;
}
