/* Lua strings.lua:345-355: printf flags. Zero padding goes after the sign and the 0x prefix
 * (7.19.6.1p6 "0" flag: "leading zeros (following any indication of sign or base)"). */
#include <stdio.h>
int main(void) {
    printf("[%#12o][%#10x][%#-17X][%013i][%2.5d][%.u]\n", 10, 100, 100, -100, -100, 0u);
    printf("[%+#014.0f][%-16c][%+.3G][%.0s][%.s]\n", 100.0, 97, 1.5, "alo", "alo");
    printf("[%#.0e][%#g][%#.3g][%#x][%#o]\n", 5.0, 1.0, 2.0, 0, 0);
    return 0;
}
