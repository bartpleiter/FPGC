int main(void)
{
    int count = 0;
    int i;
    int j;
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            if (j > i)
                break;
            if ((i + j) % 2)
                continue;
            count++;
        }
    }
    return count;
}
