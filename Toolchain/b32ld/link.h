/* b32ld: the linker. It chooses the inputs, lays them out, finds the global symbols and patches
   the relocations. */
#ifndef B32LD_LINK_H
#define B32LD_LINK_H

#include "obj.h"

/* Link the members (all of them, in command-line order; objects have group 0, the members of an
   archive its group) into an image at base. gc leaves out the sections that nothing reaches
   (--gc-sections). On success returns 0, and *words holds the image (*count words, to be freed
   by the caller), and *map the map of the image (--map: text, to be freed by the caller). On
   failure returns 1, a message in err, and *map is NULL. The members are not freed. */
int link_inputs(Member *all, int n, unsigned long base, int gc, int want_map, unsigned long **words,
                unsigned long *count, char **map, char *err, unsigned long errlen);

#endif
