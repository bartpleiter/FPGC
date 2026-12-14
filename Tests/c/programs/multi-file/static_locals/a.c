int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int next_b(void);
static int next_a(void) { static int n = 10; return n++; }
int main(void) { pr(next_a()); pr(next_b()); pr(next_a()); pr(next_b()); pr(next_b()); return next_a(); }
