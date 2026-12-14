#include <stdio.h>
#define MODE 0
#define A 0
#define B 1
#define C 2
int main(void) {
    int n = 0;
#if (MODE == A)
    n += 1;
#elif (MODE == B)
    n += 100;
#elif 1
    n += 200;
#else
    n += 300;
#endif
#if 1
    n += 2;
#elif 1
    n += 400;
#else
    n += 500;
#endif
#if 1
    n += 4;
#  if 0
    n += 600;
#  elif 1
    n += 8;
#  else
    n += 700;
#  endif
#elif 1
    n += 800;
#else
#  error must be skipped
#endif
#if 0
    n += 900;
#elif MODE == A
    n += 16;
#elif 1
    n += 1000;
#else
    n += 1100;
#endif
#ifdef MODE
    n += 32;
#elif 1
    n += 1200;
#else
    n += 1300;
#endif
#ifndef MODE
    n += 1400;
#elif defined(A)
    n += 64;
#else
    n += 1500;
#endif
    printf("%d\n", n);
    return 0;
}
