/* locale.h: the locales (C99 7.11). Only the "C" locale exists here: b32cc's printf
   and the ctype tables are the C locale's, and nothing in the machine's programs asks
   for another one, so setlocale accepts "C" and refuses the rest. */

#ifndef B32C_LOCALE_H
#define B32C_LOCALE_H

#define LC_ALL 0
#define LC_COLLATE 1
#define LC_CTYPE 2
#define LC_MONETARY 3
#define LC_NUMERIC 4
#define LC_TIME 5

struct lconv {
  char *decimal_point;     /* "." in the C locale */
  char *thousands_sep;
  char *grouping;
  char *int_curr_symbol;
  char *currency_symbol;
  char *mon_decimal_point;
  char *mon_thousands_sep;
  char *mon_grouping;
  char *positive_sign;
  char *negative_sign;
  int int_frac_digits;
  int frac_digits;
  char p_cs_precedes;
  char p_sep_by_space;
  char n_cs_precedes;
  char n_sep_by_space;
  char p_sign_posn;
  char n_sign_posn;
  /* C99 7.11.2.1: the int_ members (glibc has them too) */
  int int_p_cs_precedes;
  int int_n_cs_precedes;
  int int_p_sep_by_space;
  int int_n_sep_by_space;
  int int_p_sign_posn;
  int int_n_sign_posn;
};

/* C99 7.11p1: locale.h defines NULL; stddef.h is not included here */
#ifndef NULL
#define NULL ((void *)0)
#endif

char *setlocale(int category, const char *locale);
struct lconv *localeconv(void);

#endif