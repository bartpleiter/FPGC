int putchar(int c);

int grid[10][10];
int next[10][10];

int alive(int r, int c)
{
    if (r < 0 || r >= 10 || c < 0 || c >= 10)
        return 0;
    return grid[r][c];
}

void step(void)
{
    for (int r = 0; r < 10; r++)
        for (int c = 0; c < 10; c++) {
            int n = 0;
            for (int dr = -1; dr <= 1; dr++)
                for (int dc = -1; dc <= 1; dc++)
                    if (dr || dc)
                        n += alive(r + dr, c + dc);
            next[r][c] = n == 3 || (n == 2 && grid[r][c]);
        }
    for (int r = 0; r < 10; r++)
        for (int c = 0; c < 10; c++)
            grid[r][c] = next[r][c];
}

void show(void)
{
    for (int r = 0; r < 10; r++) {
        for (int c = 0; c < 10; c++)
            putchar(grid[r][c] ? '#' : '.');
        putchar('\n');
    }
    putchar('\n');
}

int main(void)
{
    int count = 0;
    grid[1][2] = 1;
    grid[2][3] = 1;
    grid[3][1] = grid[3][2] = grid[3][3] = 1;
    grid[7][7] = grid[7][8] = grid[8][7] = grid[8][8] = 1;
    show();
    for (int i = 0; i < 8; i++)
        step();
    show();
    for (int r = 0; r < 10; r++)
        for (int c = 0; c < 10; c++)
            count += grid[r][c];
    return count;
}
