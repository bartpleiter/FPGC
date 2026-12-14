int main(void)
{
    int x = 100;
    int r = 0;
    x += 23; r = r * 3 + x % 7;
    x -= 50; r = r * 3 + x % 7;
    x *= 3;  r = r * 3 + x % 7;
    x /= 4;  r = r * 3 + x % 7;
    x %= 37; r = r * 3 + x % 7;
    x <<= 3; r = r * 3 + x % 7;
    x >>= 1; r = r * 3 + x % 7;
    x &= 0x5d; r = r * 3 + x % 7;
    x |= 0x120; r = r * 3 + x % 7;
    x ^= 0x3ff; r = r * 3 + x % 7;
    return (r + x) & 255;
}
