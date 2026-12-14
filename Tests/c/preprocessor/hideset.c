#define f(a) a*g
#define g(a) f(a)
f(2)(9)
#define AA BB
#define BB AA
AA BB
#define rec(x) rec(x) + x
rec(rec(1))
#define obj fn
#define fn(x) obj(x)
obj(1) fn(2)
#define lparen (
#define call(x) x
call lparen 3)
#define q(x) x
#define r q(r)
r
