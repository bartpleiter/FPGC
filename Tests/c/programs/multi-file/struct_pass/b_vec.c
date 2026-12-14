#include "common.h"
struct Vec mk(int x, int y) { struct Vec v = { x, y, 'v' }; return v; }
struct Vec add(struct Vec a, struct Vec b) { struct Vec r; r.x = a.x + b.x; r.y = a.y + b.y; r.tag = 'A'; return r; }
