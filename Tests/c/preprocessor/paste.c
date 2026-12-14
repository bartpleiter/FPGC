#define cat(a, b) a ## b
#define xcat(a, b) cat(a, b)
#define cat3(a, b, c) a ## b ## c
#define ONE 1
cat(x, y) cat(x, 1) cat(1, 2) cat(_, 9) cat(-, >) cat(<<, =) cat(+, +) cat(&, &)
cat(ONE, 2) xcat(ONE, 2) cat3(a, b, c) cat3(, , z) cat(, ) cat(a, ) cat(, b)
xcat(xcat(1, 2), 3)
#define FIELD(n) int field_ ## n;
FIELD(a) FIELD(b) FIELD(10)
#define MK(t, n) t n ## _var = n ## 0
MK(int, v);
