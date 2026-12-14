int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void say(char *s) { while (*s) putchar(*s++); putchar(10); }
int name_len(void) { return sizeof __func__; }
char *who(void) { return (char *)__func__; }
int main(void) {
    say((char *)__func__); say(who()); pr(name_len()); pr(sizeof __func__);
    return __func__[0];
}
