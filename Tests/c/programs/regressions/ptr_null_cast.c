int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef void (*actionf_v)(void);
int main(void) {
    actionf_v a = (actionf_v)((void *)0); /* NULL to a function pointer */
    actionf_v b = (actionf_v)0;
    actionf_v d = (actionf_v)(-1);        /* an integer constant goes too */
    int x = 42;
    void *p = &x;
    pr(a == b);
    pr(d != b);
    pr((long)p == 42); /* long, not int: same size as a pointer under gcc -m32 and 64-bit gcc */
    return 0;
}