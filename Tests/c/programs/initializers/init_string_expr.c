/* A string literal initializes a char array only when it is the whole
   initializer: "abc"[i] is an expression, a char (C99 6.7.8p14). */
int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void prs(char *s) { while (*s) putchar(*s++); putchar(10); }

struct R { int m0; unsigned m1; char ma[8]; };
struct S { char s[4]; char t[4]; };

int g = 2;
struct S gs = {"ab", "cd"};

int main(void) {
    struct R r = {1, 2, "gnode2tb"[g & 7], 'z', .ma[7] = 'w'};
    char a[4] = {"abc"[2], "def" "ghi"[4]};
    char b[3] = "ab";
    char c[6] = {"hello"[g], "x"[0]};
    struct S s = {"pq"[1], 'r', .t = "st"};
    struct S s2 = {{"uv"[0]}, "w"};
    struct S s3 = {"ab"[1], "cd"[0], 'k'};
    int i;
    pr(r.m0); pr(r.m1);
    for (i = 0; i < 8; i++) pr(r.ma[i]);
    for (i = 0; i < 4; i++) pr(a[i]);
    prs(b); pr(c[0]); pr(c[1]); pr(c[2]);
    for (i = 0; i < 4; i++) { pr(s.s[i]); pr(s.t[i]); }
    for (i = 0; i < 4; i++) { pr(s2.s[i]); pr(s2.t[i]); }
    for (i = 0; i < 4; i++) { pr(gs.s[i]); pr(gs.t[i]); pr(s3.s[i]); pr(s3.t[i]); }
    return 0;
}
