/* locale.c: setlocale and localeconv. Only "C" exists (see include/locale.h). */

#include "locale.h"
#include "string.h"

static char cur_locale[] = "C";
static char decimal_point[] = ".";
static char no_string[] = "";

struct lconv *localeconv(void) {
  static struct lconv conv;
  conv.decimal_point = decimal_point;
  conv.thousands_sep = no_string;
  conv.grouping = no_string;
  conv.int_curr_symbol = no_string;
  conv.currency_symbol = no_string;
  conv.mon_decimal_point = no_string;
  conv.mon_thousands_sep = no_string;
  conv.mon_grouping = no_string;
  conv.positive_sign = no_string;
  conv.negative_sign = no_string;
  conv.int_frac_digits = 127;   /* CHAR_MAX: not applicable in the C locale */
  conv.frac_digits = 127;
  conv.p_cs_precedes = 127;
  conv.p_sep_by_space = 127;
  conv.n_cs_precedes = 127;
  conv.n_sep_by_space = 127;
  conv.p_sign_posn = 127;
  conv.n_sign_posn = 127;
  conv.int_p_cs_precedes = 127;   /* the int_ members, not applicable in "C" */
  conv.int_n_cs_precedes = 127;
  conv.int_p_sep_by_space = 127;
  conv.int_n_sep_by_space = 127;
  conv.int_p_sign_posn = 127;
  conv.int_n_sign_posn = 127;
  return &conv;
}

char *setlocale(int category, const char *name) {
  (void)category;
  if (name == 0) return cur_locale;            /* ask for the current locale */
  if (name[0] == '\0' || strcmp(name, "C") == 0) return cur_locale;
  return 0;                                    /* any other locale is not here */
}