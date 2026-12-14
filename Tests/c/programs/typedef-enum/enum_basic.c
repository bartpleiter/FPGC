int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
enum Color { RED, GREEN, BLUE };
enum { A = 5, B, C = 10, D };
enum Neg { M = -3, N, O, P = 100, Q };
int main(void) {
    enum Color c = BLUE;
    pr(RED); pr(GREEN); pr(BLUE); pr(A); pr(B); pr(C); pr(D);
    pr(M); pr(N); pr(O); pr(P); pr(Q);
    pr(c); pr(sizeof(enum Color)); pr(sizeof c); pr(sizeof RED);
    return c + D;
}
