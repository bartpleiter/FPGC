int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
unsigned long long fnv(const char *s) { unsigned long long h = 0xcbf29ce484222325ULL; while (*s) { h ^= (unsigned char)*s++; h *= 0x100000001b3ULL; } return h; }
long long gcd(long long a, long long b) { while (b) { long long t = a % b; a = b; b = t; } return a; }
unsigned long long powmod(unsigned long long b, unsigned long long e, unsigned long long m) { unsigned long long r = 1; b %= m; while (e) { if (e & 1) r = r * b % m; b = b * b % m; e >>= 1; } return r; }
int popcount(unsigned long long v) { int n = 0; while (v) { n += (int)(v & 1); v >>= 1; } return n; }
long long fib(int n) { long long a = 0, b = 1, t; while (n--) { t = a + b; a = b; b = t; } return a; }
int main(void) {
    p64(fnv("hello")); p64(fnv("")); p64(gcd(1071LL * 1000000007, 462LL * 1000000007)); p64(powmod(3, 1000000, 1000000007));
    pr(popcount(0xFFFFFFFFFFFFFFFFULL)); pr(popcount(0x8000000100000001ULL)); p64(fib(90));
    p64(fib(90) / fib(45)); p64(fib(90) % 1000000007); p64(fib(80) * 3 >> 7);
    return 0;
}
