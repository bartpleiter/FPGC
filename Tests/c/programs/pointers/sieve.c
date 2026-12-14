int main(void)
{
    int composite[2000];
    int count = 0;
    for (int i = 0; i < 2000; i++)
        composite[i] = 0;
    for (int i = 2; i < 2000; i++) {
        if (composite[i])
            continue;
        count++;
        for (int j = i * i; j < 2000; j += i)
            composite[j] = 1;
    }
    return count % 256;
}
