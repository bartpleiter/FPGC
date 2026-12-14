#include <stdio.h>
static int pick(int x) {
    int r = 0;
    switch (x) {
        r = 100;
        {
            int y = 5;
            r += 1;
            case 1:
                r += 10;
            {
                case 2:
                    r += 20;
                    break;
            }
            r += y;
        }
        default:
            r += 1000;
            break;
        case 3:
            r += 3;
    }
    return r;
}
static int single(int x) {
    switch (x) case 4: return 44;
    switch (x) default: if (x > 10) return 99;
    switch (x)
        case 5:
            switch (x) {
                case 5: return 55;
            }
    return -1;
}
static int duff(int n) {
    int count = 0, k = (n + 3) / 4;
    if (n == 0) return 0;
    switch (n % 4) {
    case 0: do { count++;
    case 3:      count++;
    case 2:      count++;
    case 1:      count++;
            } while (--k > 0);
    }
    return count;
}
int main(void) {
    int i;
    for (i = 0; i < 5; i++) printf("%d ", pick(i));
    printf("\n%d %d %d %d\n", single(4), single(5), single(11), single(0));
    for (i = 0; i < 10; i++) printf("%d ", duff(i));
    printf("\n");
    return 0;
}
