int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int main(void) {
    int i, j, total = 0;
    for (i = 0; i < 6; i++) {
        switch (i % 3) {
        case 0:
            for (j = 0; j < 5; j++) {
                switch (j) {
                case 1: continue;
                case 3: break;
                default: total += j;
                }
                if (j == 3) break;
            }
            pr(total);
            break;
        case 1:
            switch (i) { case 1: total += 100; break; case 4: total += 1000; }
            continue;
        default:
            total *= 2;
        }
        pr(i * 1000 + total % 1000);
    }
    i = 0;
    while (1) {
        switch (i++) { case 5: goto out; default: continue; }
    }
out:
    pr(i);
    return total % 256;
}
