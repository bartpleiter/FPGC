/* a macro whose body names itself, defined in an included header.
 * The name in the body must not expand again (6.10.3.4p2). */
static int err(const char *s) { return s[0]; }
static int count = 3;
static int twice(int a, int b) { return a * 10 + b; }
#ifdef NO_STRINGS
#define err(x, y) 0
#elif defined(USER_MESSAGES)
#define err(x, y) err(y)
#else
#define err(x, y) err(x)
#endif
#define errp(x, y) ((err(x, y)) ? (char *)0 : (char *)0)
#define count (count + 1)
#define twice(a) twice(a, a)
