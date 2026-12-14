/* a lone ';' at file scope is accepted (Wren's DEFINE_BUFFER) */
#include <stdio.h>
#define DEFINE_GET(name, T) T get##name(T *p) { return *p; }
DEFINE_GET(Int, int);
DEFINE_GET(Char, char);
;
;;
static int g = 7;;
int main(void) {
    int i = 5; char c = 'x';
    printf("%d %c %d\n", getInt(&i), getChar(&c), g);
    return 0;
}
