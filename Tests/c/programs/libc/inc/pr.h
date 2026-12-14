/* Printing without printf: numbers and strings, each followed by a space. */
static void pr(long v) { unsigned long u = v < 0 ? -(unsigned long)v : (unsigned long)v; char b[12]; int n = 0; if (v < 0) putchar('-'); do { b[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (n) putchar(b[--n]); putchar(' '); }
static void pru(unsigned long u) { char b[12]; int n = 0; do { b[n++] = (char)('0' + u % 10); u /= 10; } while (u); while (n) putchar(b[--n]); putchar(' '); }
static void prx(unsigned long long u) { char b[17]; int n = 0; do { b[n++] = "0123456789abcdef"[u & 15]; u >>= 4; } while (u); while (n) putchar(b[--n]); putchar(' '); }
static void prs(const char *s) { putchar('['); while (*s) putchar(*s++); putchar(']'); putchar(' '); }
static void sign(int v) { putchar(v < 0 ? '<' : v > 0 ? '>' : '='); putchar(' '); }
static void nl(void) { putchar('\n'); }
