/* multi-character constants (C99 6.4.4.4p10: the value is implementation-defined; gcc gives 'ab' = 0x6162 and 'abcd' = 0x61626364) */
#include <stdio.h>
int main(void)
{
    printf("%d\n", 'ab' == 0x6162);
    printf("%x\n", (unsigned)'abcd');
    return 0;
}
