#include "common.h"
/* no extern declaration here: the inline definition is used for calls, and this
   function's address must still be the external one */
int (*get_tw_b(void))(int) { return tw; }
