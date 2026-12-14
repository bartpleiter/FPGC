#define YES
#ifdef YES
int a = 1;
#ifdef NO
int b = 2;
#foo this is skipped
#ifdef YES
int c = 3;
#else
int d = 4;
#endif
#else
int e = 5;
#endif
#ifndef NO
int f = 6;
#endif
#else
int g = 7;
#endif
#ifndef YES
#error not reached
#else
int h = 8;
#endif
#
# /* a null directive with a comment */
#undef YES
#ifdef YES
int i = 9;
#endif
