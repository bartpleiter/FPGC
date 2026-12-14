int calls;
int history[8];

int next(int v)
{
    history[calls % 8] = v;
    calls++;
    return v + calls;
}

int main(void)
{
    int v = 0;
    for (int i = 0; i < 20; i++)
        v = next(v) % 1000;
    return (v + calls + history[3] + history[7]) % 256;
}
