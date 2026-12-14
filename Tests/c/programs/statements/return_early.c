int main(void)
{
    int i = 0;
    while (1) {
        i += 7;
        if (i > 50)
            return i;
    }
    i = 99;
    return i;
}
