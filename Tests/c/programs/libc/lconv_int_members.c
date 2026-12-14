#include <locale.h>
#include <stdio.h>
int main(void) {
    struct lconv *lc = localeconv();
    printf("%d %d\n", lc->int_p_sep_by_space, lc->int_n_sign_posn);
    return 0;
}
