int main(void)
{
    int h = 0;
    int i;
    for (i = 0; i < 200000; i++) {
        h = h * 31 + i;
        h = h & 0xffffff;
    }
    return h & 255;
}
