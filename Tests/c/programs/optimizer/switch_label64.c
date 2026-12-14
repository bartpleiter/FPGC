/* a 64-bit case label of an unsigned long long switch kept only 32 bits (C99 6.8.4.2p2). */
int putchar(int);
unsigned long long g2 = 4294967295u;
int hex(int v) { int i; int d; for (i = 28; i >= 0; i -= 4) { d = (v >> i) & 15; putchar(d < 10 ? 48 + d : 87 + d); } putchar(10); }
int main(void) {
    int h;
    h = 1;
    switch (g2) {
    case 0x7FFFFFFFFFFFFFFFLL:
        h = h * 31 + 5;
        break;
    case 5:
        h = h * 31 + 6;
        break;
    }
    hex(h);
    return 0;
}
