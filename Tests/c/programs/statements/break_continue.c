int main(void)
{
    int s = 0;
    int i;
    for (i = 0; i < 20; i++) {
        if (i % 3 == 0)
            continue;
        if (i > 14)
            break;
        s += i;
    }
    i = 0;
    while (1) {
        i++;
        if (i & 1)
            continue;
        s++;
        if (i >= 10)
            break;
    }
    do {
        s++;
        if (s)
            break;
        s = 1000;
    } while (1);
    return s;
}
