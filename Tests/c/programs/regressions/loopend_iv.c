/* loopend: a counted loop can test a walking pointer against an end value
 * computed once before the loop instead of testing the count. One case per
 * condition the pass must rewrite or refuse; output is compared against gcc,
 * so a wrong rewrite or a wrong refusal shows up as a difference. The count
 * is never read inside a body: a loop that reads it keeps the count test. */
int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }

static int a[32], b[32];

int main(void) {
    int i, n, *p, *q;

    for (i = 0; i < 32; i++) { a[i] = i; b[i] = 100 + i; }

    /* a do-while, one pointer walks, step 1: the body runs n+1 times */
    p = a; n = 5;
    do { *p = b[0]; p++; } while (n--);
    pr(a[0]); pr(a[5]); pr(a[6]);

    /* step 2: the end value needs a multiply, K is not 1 */
    p = a; n = 4;
    do { *p = b[0]; p += 2; } while (n--);
    pr(a[8]); pr(a[10]);

    /* count 0: a do-while body still runs once */
    p = a; n = 0;
    do { *p = b[0]; p++; } while (n--);
    pr(a[0]); pr(a[1]);

    /* a while (pretest) shape: the test runs before the first body */
    p = a; n = 3;
    while (n--) { *p = b[0]; p++; }
    pr(a[2]); pr(a[3]);

    /* pointer and int induction variables: i counts, p walks. The count is
     * not read after the loop: the do-while shape there hits a latchdec bug
     * (see the note on the last case). */
    p = a; i = 6;
    do { *p = b[0]; p++; } while (i--);
    pr(a[5]); pr(a[6]);

    /* an int walks: a[i] is addressed by it, n counts */
    i = 0; n = 5;
    do { a[i] = b[i]; i++; } while (n--);
    pr(a[4]); pr(a[5]); pr(i);

    /* two pointers walk: either one may become the test's walker */
    p = a; q = b; n = 4;
    do { *p = *q; p++; q++; } while (n--);
    pr(a[0]); pr(a[4]); pr(a[5]);

    /* two pointers walk in a while (pretest) loop, the count not read after
     * it: the pass rewrites it, the walker walks */
    p = a; q = b; n = 7;
    while (n--) { *p = *q; p++; q++; }
    pr(a[7]); pr(a[8]);

    /* the count IS read after a while loop: the exit edge carries the
     * decremented count, so the pass refuses and the count test stays. (A
     * post-loop read of a DO-WHILE count still fails IR verify in latchdec --
     * pre-existing, the decrement is defined in the latch, which does not
     * dominate the exit edge.) */
    p = a; q = b; n = 7;
    while (n--) { *p = *q; p++; q++; }
    pr(n); pr(a[7]);

    return 0;
}