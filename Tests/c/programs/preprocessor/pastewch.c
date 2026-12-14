#include <stdio.h>
#define cat(a, b) a ## b
#define S(x) #x
#define XS(x) S(x)
int main(void) {
  printf("%s\n", XS(cat(L, 'q')));
  return 0;
}
