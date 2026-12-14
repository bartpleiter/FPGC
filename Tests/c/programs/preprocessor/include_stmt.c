#include "inc/pr.h"
#define STEP 3
int main(void) {
    int total = 0, count = 0, i;
    for (i = 0; i < 10; i++) {
#include "inc/step.h"
    }
    pr(total);
    pr(count);
#undef STEP
#define STEP 5
    for (i = 0; i < 4; i++) {
#include "inc/step.h"
    }
    pr(total);
    return count;
}
