#define N 10
#define M (N + 1)
#define EMPTY
#define NEG -N
#define SELF SELF + 1
#define A B
#define B A
#define LONG 1 + \
    2 + \
    3
#define N 10
#define PAREN (x)
int a = N; int b = M * M; int c EMPTY = NEG;
int d = SELF; int e = A; int f = B;
int g = LONG;
int h = PAREN;
#undef N
int N = 3;
#define N 20
int i = N EMPTY EMPTY;
#undef UNDEFINED_ONE
int j = -NEG;
