int putchar(int c);

int col[8];
int diag1[15];
int diag2[15];
int pos[8];
int solutions;

void show(void)
{
    for (int r = 0; r < 8; r++)
        putchar('1' + pos[r]);
    putchar('\n');
}

void place(int r)
{
    if (r == 8) {
        solutions++;
        if (solutions <= 3)
            show();
        return;
    }
    for (int c = 0; c < 8; c++) {
        if (col[c] || diag1[r + c] || diag2[r - c + 7])
            continue;
        col[c] = diag1[r + c] = diag2[r - c + 7] = 1;
        pos[r] = c;
        place(r + 1);
        col[c] = diag1[r + c] = diag2[r - c + 7] = 0;
    }
}

int main(void)
{
    place(0);
    return solutions;
}
