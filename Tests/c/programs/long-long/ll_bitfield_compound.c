int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
/* Compound assignment to an int bit-field with a long long operand: a op b in 64 bits,
   then converted to the bit-field's declared type and written. */
struct R { long b0 : 22; short b1 : 7; unsigned b2 : 5; signed char m0; _Bool f : 1; } r, *pr_ = &r;
const long long cg = 0x123456789LL;
unsigned long long cu = 0xF0000000FFFFFF85ULL;
long long id(long long v) { return v; }
int main(void) {
    struct R s = {100, -3, 7, 1, 0};
    r.b0 = 1000; r.b1 = 20; r.b2 = 9;
    r.b0 &= cg; pr(r.b0);
    r.b1 ^= (cg | r.b2); pr(r.b1);
    r.b2 += cu; pr(r.b2);
    pr_->b0 -= id(-0x7FFFFFFFFFLL); pr(pr_->b0);
    s.b1 |= cu; pr(s.b1);
    s.b0 += cg + s.b1; pr(s.b0);
    s.b2 -= id(40); pr(s.b2);
    s.f |= cu; pr(s.f);
    s.f &= 0x100000000LL; pr(s.f);
    r.b0 ^= 0x8000000000000001LL; pr(r.b0);
    long long t = (s.b1 += 0x10000000000LL);
    pr((int)t); pr(t < 0); pr(s.b1);
    return 0;
}
