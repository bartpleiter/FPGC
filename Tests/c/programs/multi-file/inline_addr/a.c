#include "common.h"
extern int tw(int x); /* the one declaration without inline: the external definition */
int (*get_tw_a(void))(int) { return tw; }
int main(void) {
    printf("same=%d call=%d\n", get_tw_a() == get_tw_b(), tw(3));
    return 0;
}
