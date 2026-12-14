int primes[6] = {2, 3, 5, 7, 11, 13};
int partial[5] = {1, 2};
int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
int halves[3][2] = {{1}, {2, 3},};
int trailing[3] = {7, 8, 9,};
int neg[2] = {-1, 'a' - 'b'};

int main(void)
{
    int r = 0;
    for (int i = 0; i < 6; i++)
        r += primes[i];
    for (int i = 0; i < 5; i++)
        r = r * 2 + partial[i];
    r += m[1][2] * 10 + m[0][1];
    r += halves[0][1] + halves[1][1] * 100;
    r += trailing[2] + neg[0] + neg[1];
    return r % 256;
}
