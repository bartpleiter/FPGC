#ifndef GEOM_H
#define GEOM_H
#include "pr.h"
#define GRID 8
#define CELLS GRID * GRID
struct Pt { int x, y; };
static int manhattan(struct Pt a, struct Pt b) {
    int dx = a.x - b.x, dy = a.y - b.y;
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
}
#endif
