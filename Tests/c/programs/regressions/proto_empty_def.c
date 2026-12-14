#include <stdio.h>
int main(void);
int helper(void);
int helper() { return 41; }
int twice(int);
int main() {
    printf("%d\n", helper() + 1);
    return 0;
}
