int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
extern int g;
extern int arr[];
extern const char msg[];
int tentative;
int tentative;
int get_g(void);
int main(void) {
    extern int late;
    pr(g); pr(arr[2]); pr(msg[1]); pr(tentative); tentative = 9; pr(get_g()); pr(late);
    return msg[0];
}
