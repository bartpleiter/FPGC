/* an integer cast to a float rounds to the float (C99 6.3.1.4);
   920710-1: 16777217L != (float)16777217e0 must be false */
int main(void) {
    if (16777217L != (float)16777217e0) return 1;
    if ((float)16777217L != 16777216.0f) return 2;
    return 0;
}
