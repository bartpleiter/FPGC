#include <stdio.h>
%:define CAT(a,b) a %:%: b
int arr<:3:> = <% 1, 2, 3 %>;
int main(void) {
    printf("%d %d\n", arr<:1:>, CAT(1,2));
    return 0;
}
