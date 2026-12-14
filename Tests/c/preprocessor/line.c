int a = __LINE__;
#define L __LINE__
#define g(x, y) x y
#define h() L
int b = g(L,
 L); int c = h(
 );
int d = L
;
int e = __LINE__ + \
 __LINE__;
#line 100
int f = __LINE__;
int g2 = __LINE__;
#line 200 "renamed.c"
int h2 = __LINE__; const char *file = __FILE__;
#define LINE_NUM 300
#line LINE_NUM
int i = __LINE__;
