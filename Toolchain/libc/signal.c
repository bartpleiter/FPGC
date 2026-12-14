/* signal.c: the signals (see include/signal.h). Nothing in the machine delivers a signal,
   so a handler is entered only by raise(); signal() keeps the table of installed handlers
   and hands back the one that was there. */

#include "signal.h"
#include <errno.h>

static sighandler_t table[SIGNSIG];

sighandler_t signal(int sig, sighandler_t disp) {
  sighandler_t was;
  if (sig < 1 || sig >= SIGNSIG) { errno = EINVAL; return SIG_ERR; } /* 7.14.1.1p8 */
  was = table[sig];
  if (was == SIG_DFL) was = SIG_DFL;  /* nothing installed: the default action */
  table[sig] = disp;
  return was;
}

int raise(int sig) {
  sighandler_t handler;
  if (sig < 1 || sig >= SIGNSIG) return 1;
  handler = table[sig];
  if (handler != SIG_DFL && handler != SIG_IGN && handler != SIG_ERR) handler(sig);
  return 0;
}