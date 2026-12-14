int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef unsigned short U16;
typedef signed char I8;
typedef U16 W;
typedef W *WP;
int main(void) {
    int x = 70000;
    U16 arr[2];
    WP p = arr;
    pr((U16)x); pr((I8)200); pr((W)-1); pr(sizeof(W) + sizeof(WP));
    p[0] = (W)x; p[1] = (I8)-1;
    pr(arr[0]); pr(arr[1]);
    pr((U16)-1 > 0); pr((I8)-1 < 0);
    return (I8)x;
}
