/* lua_libc.c: what Lua 5.4.7 needs from libc,
 * against gcc -m32 with glibc. Floats print as Lua does (%.14g) or, where C99 Annex F
 * fixes the result exactly, as their sign and class. */
#include <errno.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static jmp_buf top;
static int depth;

static void dive(int n) {
  char pad[40];
  memset(pad, n, sizeof pad);
  depth = n;
  if (n == 5)
    longjmp(top, 42);
  if (n > 100)
    return;
  dive(n + 1);
  depth = -pad[0]; /* not reached */
}

static int caught(int v) {
  jmp_buf here;
  volatile int stage = 0;
  int r = setjmp(here);
  if (r == 0) {
    stage = 1;
    longjmp(here, v);
  }
  return r * 10 + stage;
}

static void sign(const char *what, double x) {
  if (x != x)
    printf("%s nan\n", what);
  else if (x == 0)
    printf("%s %szero\n", what, 1 / x < 0 ? "-" : "+");
  else if (x == HUGE_VAL || x == -HUGE_VAL)
    printf("%s %sinf\n", what, x < 0 ? "-" : "+");
  else
    printf("%s %.14g\n", what, x);
}

int main(void) {
  int r, e;
  double m, inf = HUGE_VAL;
  char buf[64];
  struct tm tm;

  /* setjmp/longjmp: Lua raises every error with them (ldo.c) */
  r = setjmp(top);
  if (r == 0) {
    dive(0);
    printf("dive returned\n");
  } else {
    printf("longjmp %d depth %d\n", r, depth);
  }
  printf("caught %d %d\n", caught(7), caught(0)); /* longjmp(b, 0) returns 1 */

  /* math: the functions math.lua checks */
  printf("sqrt %.17g %.17g\n", sqrt(2.0), sqrt(1e300));
  printf("exp %.14g %.14g log %.14g %.14g log10 %.14g %.14g\n", exp(1.0), exp(-3.5), log(10.0),
         log(0.125), log10(1000.0), log10(2.0));
  printf("cos %.14g %.14g acos %.14g asin %.14g atan2 %.14g %.14g %.14g\n", cos(0.0), cos(1.0),
         acos(-1.0), asin(0.5), atan2(1.0, 1.0), atan2(-1.0, -1.0), atan2(0.0, -1.0));
  printf("pow %.14g %.14g %.14g %.14g %.14g\n", pow(2.0, 10.0), pow(2.0, 0.5), pow(-2.0, 3.0),
         pow(10.0, -2.0), pow(1.5, 2.5));
  sign("pow(0,-1)", pow(0.0, -1.0));
  sign("pow(-8,1/3)", pow(-8.0, 1.0 / 3.0));
  sign("pow(1,nan)", pow(1.0, inf - inf));
  printf("ceil %.17g %.17g %.17g\n", ceil(3.4), ceil(-3.4), ceil(9007199254740991.0));
  sign("ceil(-0.5)", ceil(-0.5));
  printf("floor %.17g %.17g\n", floor(2.5), floor(-2.5));
  sign("floor(-0.0)", floor(-0.0));
  printf("fmod %.17g %.17g %.17g %.17g\n", fmod(7.5, 2.0), fmod(-7.5, 2.0), fmod(7.5, -2.0),
         fmod(1e17, 3.0));
  sign("fmod(-0,1)", fmod(-0.0, 1.0));
  sign("fmod(3,inf)", fmod(3.0, inf));
  sign("fmod(inf,1)", fmod(inf, 1.0));
  sign("fmod(1,0)", fmod(1.0, 0.0));
  m = frexp(48.0, &e);
  printf("frexp %.17g %d", m, e);
  m = frexp(-0.15625, &e);
  printf(" %.17g %d", m, e);
  m = frexp(0.0, &e);
  printf(" %.17g %d\n", m, e);
  printf("ldexp %.17g %.17g %.17g\n", ldexp(0.75, 4), ldexp(1.0, -1074), ldexp(1.0, 1023));
  sign("ldexp(1,1024)", ldexp(1.0, 1024));
  sign("HUGE_VAL", HUGE_VAL);

  /* strings */
  printf("strcoll %d %d %d\n", strcoll("abc", "abd") < 0, strcoll("b", "a") > 0, strcoll("x", "x") == 0);
  printf("strerror %d\n", strerror(EDOM) != NULL && strlen(strerror(EDOM)) > 0);

  /* stdio: stdin is at end of file in both runs */
  r = fgets(buf, sizeof buf, stdin) == NULL;
  printf("fgets %d feof %d", r, feof(stdin) != 0);
  clearerr(stdin);
  printf(" after clearerr %d\n", feof(stdin) != 0);
  printf("BUFSIZ %d _IONBF %d\n", BUFSIZ > 0, _IONBF != _IOFBF && _IONBF != _IOLBF);

  /* locale and signal: the "C" locale only; signal may do nothing */
  printf("setlocale %s %d\n", setlocale(LC_ALL, NULL), setlocale(LC_NUMERIC, "C") != NULL);
  printf("decimal_point %s\n", localeconv()->decimal_point);
  r = signal(SIGINT, SIG_IGN) != SIG_ERR;
  printf("signal %d %d\n", r, signal(SIGINT, SIG_DFL) == SIG_IGN);

  /* time: no clock on b32emu, so only what doesn't depend on it */
  printf("CLOCKS_PER_SEC %d difftime %.17g\n", CLOCKS_PER_SEC > 0, difftime((time_t)1000, (time_t)250));
  memset(&tm, 0, sizeof tm);
  tm.tm_year = 124;
  tm.tm_mon = 1;
  tm.tm_mday = 29;
  tm.tm_hour = 13;
  tm.tm_min = 5;
  tm.tm_sec = 9;
  tm.tm_wday = 4;
  tm.tm_yday = 59;
  r = (int)strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S %j %%", &tm);
  printf("strftime %d %s\n", r, buf);
  return 0;
}
