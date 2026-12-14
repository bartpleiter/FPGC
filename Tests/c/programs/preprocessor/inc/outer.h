/* A macro defined after a nested #include applies only to the tokens after its #define
 * (6.10.3p10, 6.10.3.4): inner.h's declaration keeps its own name. */
#include "inner.h"
#define huf_is_error err_is_error
