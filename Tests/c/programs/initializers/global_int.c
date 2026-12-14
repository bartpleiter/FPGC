int g;
int h = 5;

void bump(void)
{
    g++;
    h += g;
}

int main(void)
{
    bump();
    bump();
    bump();
    return g * 10 + h;
}
