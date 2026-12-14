/* ++ and -- on a double add to the value, not to the bit pattern
 * (torture 20000731-1; the loop never ended because x stayed 0) */
int main(void) {
    double x;
    for (x = 0; x < 20; x++)
        ;
    if (x != 20.0) return 1;
    double y = 3.5;
    if (++y != 4.5) return 2;
    if (y-- != 4.5) return 3;
    if (y != 3.5) return 4;
    if (y-- != 3.5) return 5;
    if (y != 2.5) return 6;
    float f = 0.5f;
    for (f = 0; f < 5; f++)
        ;
    if (f != 5.0f) return 7;
    return 0;
}
