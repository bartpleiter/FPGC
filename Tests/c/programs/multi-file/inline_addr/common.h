#include <stdio.h>
/* C99 6.7.4p7: an inline definition gives no external definition; 6.2.2p5: every
   declaration of an external function denotes the same function (one address). */
inline int tw(int x) { return x * 2 + 1; }
int (*get_tw_a(void))(int);
int (*get_tw_b(void))(int);
