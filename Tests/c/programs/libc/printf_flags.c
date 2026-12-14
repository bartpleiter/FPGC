#include <stdio.h>
int main(void) {
    int v[] = { 0, 7, -7, 12345, -12345 };
    unsigned u[] = { 0, 8, 255, 0xdead };
    int i;
    for (i = 0; i < 5; i++)
        printf("[%+d] [% d] [%+ d] [% +d] [%05d] [%-05d|] [%+05d] [% 05d] [%05.3d] [%+.0d] [% .0d] [%-+8d|] [%0-8d|]\n",
               v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i]);
    for (i = 0; i < 4; i++)
        printf("[%#o] [%#x] [%#X] [%#.0o] [%#.3o] [%#8x] [%#08x] [%#-8x|] [%-#8o|] [%+u] [% u] [%08u] [%#.0x]\n",
               u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i]);
    printf("[%00005d] [%--5d|] [%++d] [%##x]\n", 3, 3, 3, 3u);
    return 0;
}
