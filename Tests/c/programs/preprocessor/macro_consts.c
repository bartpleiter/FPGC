#include "inc/pr.h"
#include "inc/geom.h"
#include "inc/geom.h"
#define BIG 100000
#define NEG (-7)
#define MASK 0xFF
#define SHIFTED (MASK << 4)
#define EMPTY
#define FLAG_A
#ifdef FLAG_A
#define MODE 1
#else
#define MODE 2
#endif
int table[CELLS];
int main(void) {
    struct Pt a, b;
    int i;
    EMPTY
    for (i = 0; i < CELLS; i++) table[i] = i % GRID;
    a.x = 1; a.y = GRID - 1; b.x = GRID; b.y = 0;
    pr(manhattan(a, b));
    pr(table[CELLS - 1]);
    pr(BIG / NEG);
    pr(SHIFTED);
    pr(MODE);
    pr(sizeof table / sizeof table[0]);
    return MODE + GRID;
}
