int big[20000];
int after = 3;

int main(void)
{
    for (int i = 0; i < 20000; i++)
        big[i] = i;
    return (big[19999] + after + sizeof big / sizeof big[0]) % 256;
}
