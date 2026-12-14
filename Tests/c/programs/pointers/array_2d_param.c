void fill(int m[3][4])
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++)
            m[i][j] = (i + 1) * (j + 2);
}

int trace(int m[3][4])
{
    return m[0][0] + m[1][1] + m[2][2];
}

int main(void)
{
    int m[3][4];
    fill(m);
    return trace(m) + sizeof m[0];
}
