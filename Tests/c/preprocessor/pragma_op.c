_Pragma("weak") int a;
#define P _Pragma("pack") int
P b;
int c _Pragma("x");
#define DO_PRAGMA(x) _Pragma(#x)
DO_PRAGMA(message("hi")) int d;
