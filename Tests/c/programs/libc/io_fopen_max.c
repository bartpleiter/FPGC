#include <stdio.h>
/* C99 7.19.1p2: stdio.h defines FOPEN_MAX (the number of files that can be open at once), FILENAME_MAX and TMP_MAX */
int main(void) {
    printf("FOPEN_MAX %d\n", FOPEN_MAX >= 8);
    return 0;
}
