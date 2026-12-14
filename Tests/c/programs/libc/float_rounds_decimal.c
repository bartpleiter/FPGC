#include <float.h>
#include <stdio.h>
int main(void) {
#ifdef FLT_ROUNDS
    printf("FLT_ROUNDS %d\n", FLT_ROUNDS);
#else
    printf("no FLT_ROUNDS\n");
#endif
#ifdef DECIMAL_DIG
    printf("DECIMAL_DIG %d\n", DECIMAL_DIG);
#else
    printf("no DECIMAL_DIG\n");
#endif
    return 0;
}
