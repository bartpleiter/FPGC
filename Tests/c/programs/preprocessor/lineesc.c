#include <stdio.h>
#line 5 "a\\b\"c.c"
int main(void) {
  printf("%s %d\n", __FILE__, __LINE__);
  printf("%d\n", (int)sizeof("\n\t\"" "\x41"));
  return 0;
}
