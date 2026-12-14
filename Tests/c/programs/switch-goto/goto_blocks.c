int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int L;
int main(void) {
    int n = 0, x = 0;
    goto inner;
    {
        int y;
        n = 50;
inner:
        y = 7;
        n += y;
    }
    pr(n);
L:  L++;
    if (L < 3) goto L;
    pr(L);
a: b: c: x++;
    if (x < 4) goto b;
    pr(x);
    {
        int k = 0;
    again:
        k += 2;
        if (k < 9) goto again;
        pr(k);
    }
    goto end;
end:
    ;
    return n;
}
