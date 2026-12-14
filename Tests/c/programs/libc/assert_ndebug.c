#include <stdio.h>
#include "inc/pr.h"
#define NDEBUG
#include <assert.h>
static int calls;
static int touch(void) { calls++; return 0; }
#undef NDEBUG
#include <assert.h>
static void checked(int x) { assert(x > 0); assert(x != 99 && "not 99"); }
int main(void) {
    checked(5); checked(1);
    pr(calls); nl();
    {
#define NDEBUG
#include <assert.h>
        assert(touch());
        pr(calls); nl();
    }
    return 0;
}
