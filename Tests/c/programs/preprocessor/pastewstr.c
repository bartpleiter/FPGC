#include <stdio.h>
#define cat(a, b) a ## b
int main(void) {
  printf("%d %d\n", (int)sizeof(cat(L, "wide")), (int)(cat(L, "wide")[0] == L'w'));
  return 0;
}
