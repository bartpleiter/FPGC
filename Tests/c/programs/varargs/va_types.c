int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x; char tag; short y; };
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
void show(const char *fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt == 100) pr(__builtin_va_arg(ap, int));
        else if (*fmt == 117) pr((int)__builtin_va_arg(ap, unsigned));
        else if (*fmt == 108) p64(__builtin_va_arg(ap, long long));
        else if (*fmt == 99) { putchar(__builtin_va_arg(ap, int)); putchar(10); }
        else if (*fmt == 115) { const char *s = __builtin_va_arg(ap, const char *); while (*s) putchar(*s++); putchar(10); }
        else if (*fmt == 112) { int *p = __builtin_va_arg(ap, int *); pr(*p); }
        else if (*fmt == 80) { struct P q = __builtin_va_arg(ap, struct P); pr(q.x); putchar(q.tag); putchar(10); pr(q.y); }
    }
    __builtin_va_end(ap);
}
int main(void) {
    char c = 65;
    short s = -300;
    unsigned char uc = 250;
    _Bool b = 1;
    int k = 77;
    struct P q = { 9, 90, -9 };
    show("d", 1);
    show("dldl", 2, 0x1122334455667788LL, -3, -1LL);
    show("ccd", c, 66, s);
    show("ddu", uc, b, 4000000000u);
    show("spd", "text", &k, 5);
    show("dPd", 1, q, 2);
    show("ldldldl", 1LL, 2, 3LL, 4, 5LL, 6, 7LL);
    return 0;
}
