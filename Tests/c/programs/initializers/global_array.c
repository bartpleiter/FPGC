int ga[10];
int zeros[100];

int main(void)
{
    int s = 0;
    for (int i = 0; i < 10; i++)
        ga[i] = i * 3;
    for (int i = 0; i < 100; i++)
        s += zeros[i];
    for (int i = 0; i < 10; i++)
        s += ga[i];
    return s;
}
