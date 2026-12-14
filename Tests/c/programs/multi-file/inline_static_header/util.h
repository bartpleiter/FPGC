/* static inline in a header: each file gets its own copy, no external symbol (6.7.4) */
static inline int twice(int x) { return 2 * x; }
inline int thrice(int x) { return 3 * x; } /* an inline definition; c.c has the external one */
int use_b(int);
