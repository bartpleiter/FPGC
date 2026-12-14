#define HDR "inc/one.h"
#include HDR
#define STR(x) #x
#define XSTR(x) STR(x)
#include XSTR(inc/two.h)
int c = ONE + TWO;
