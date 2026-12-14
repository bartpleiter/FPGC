#include <stdio.h>
#include <stddef.h>
int main(int argc, char **argv) {
    printf("%d %d\n", argc >= 0, argv[argc] == NULL);
    return argc < 0;
}
