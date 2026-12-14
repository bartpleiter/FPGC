int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
typedef unsigned char Byte;
typedef int *IP;
Byte f(Byte a, Byte b) { return a + b; }
void inc(IP p) { (*p)++; }
int many(Byte a, Byte b, Byte c, Byte d, Byte e, Byte g) { return a + b + c + d + e + g; }
int main(void) {
    int x = 1;
    inc(&x); inc(&x);
    pr(f(200, 100)); pr(x); pr(many(250, 251, 252, 253, 254, 255));
    return f(255, 3);
}
