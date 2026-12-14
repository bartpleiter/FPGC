/* signal.h: the signals (C99 7.14). The machine raises no signals by itself, so a
   handler is only ever entered by a raise() from the program; signal() keeps what
   was installed and hands back what was there, the way glibc does for its first few
   calls, so that a program that saves the old handler and puts it back sees the same
   values here as under a system that delivers signals. */

#ifndef B32C_SIGNAL_H
#define B32C_SIGNAL_H

#define SIGHUP 1
#define SIGINT 2
#define SIGILL 4 /* C99 7.14: the values as glibc has them */
#define SIGQUIT 3
#define SIGABRT 6
#define SIGFPE 8
#define SIGKILL 9
#define SIGSEGV 11
#define SIGTERM 15
#define SIGBREAK 21
#define SIGWINCH 28
#define SIGNSIG 32

#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)

typedef void (*sighandler_t)(int); typedef int sig_atomic_t;

sighandler_t signal(int sig, sighandler_t disp);
int raise(int sig);

#endif