#include <stdio.h>
int main(void) { long long n = 3; typedef int row[n]; row r; r[2] = 4; printf("%d %d\n", (int)sizeof(row), r[2]); return 0; }
