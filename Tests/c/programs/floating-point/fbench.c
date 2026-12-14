/* fbench: single-precision float kernels, a benchmark of the soft float.
 * Every result is printed exactly (%.9g gives a float's 9 significant
 * digits), so gcc -m32 -msse2 -mfpmath=sse (float arithmetic in float, FLT_EVAL_METHOD 0) is the
 * oracle. No float value goes through a double except to print it. */
#include <stdio.h>

#define N 24

static float a[N][N], b[N][N], c[N][N];

/* matrix product */
static void matmul(void)
{
    int i, j, k;
    for (i = 0; i < N; i++)
        for (j = 0; j < N; j++) {
            float s = 0.0f;
            for (k = 0; k < N; k++)
                s += a[i][k] * b[k][j];
            c[i][j] = s;
        }
}

/* a few steps of a small n-body system */
struct body { float x, y, vx, vy, m; };

static struct body bs[5] = {
    {0.0f, 0.0f, 0.0f, 0.0f, 10.0f},
    {1.0f, 0.0f, 0.0f, 1.0f, 0.1f},
    {0.0f, 2.0f, -0.7f, 0.0f, 0.2f},
    {-3.0f, 0.0f, 0.0f, -0.5f, 0.05f},
    {0.0f, -4.0f, 0.45f, 0.0f, 0.3f},
};

static float isqrtf_newton(float d)
{
    /* 1/sqrt(d) by Newton's method from a fixed start, so no libm is needed */
    float y = 1.0f;
    int k;
    while (d * y * y > 4.0f)
        y *= 0.5f;
    while (d * y * y < 0.25f)
        y *= 2.0f;
    for (k = 0; k < 6; k++)
        y = y * (1.5f - 0.5f * d * y * y);
    return y;
}

static void nbody(int steps)
{
    const float dt = 0.01f;
    int s, i, j;
    for (s = 0; s < steps; s++) {
        for (i = 0; i < 5; i++)
            for (j = 0; j < 5; j++) {
                float dx, dy, d2, r, f;
                if (i == j)
                    continue;
                dx = bs[j].x - bs[i].x;
                dy = bs[j].y - bs[i].y;
                d2 = dx * dx + dy * dy + 0.01f;
                r = isqrtf_newton(d2);
                f = bs[j].m * r * r * r;
                bs[i].vx += dx * f * dt;
                bs[i].vy += dy * f * dt;
            }
        for (i = 0; i < 5; i++) {
            bs[i].x += bs[i].vx * dt;
            bs[i].y += bs[i].vy * dt;
        }
    }
}

/* comparisons, conversions and division in a loop */
static int mixed(void)
{
    float x = 0.5f, acc = 0.0f;
    int i, n = 0;
    for (i = 1; i < 400; i++) {
        x = x * 1.0001f + (float)i / 977.0f;
        if (x > 3.0f)
            x -= 2.5f;
        acc += x / (float)(i % 7 + 1);
        n += (int)(x * 10.0f);
    }
    printf("mixed %.9g %d\n", (double)acc, n);
    return n;
}

int main(void)
{
    int i, j;
    float tr = 0.0f;
    for (i = 0; i < N; i++)
        for (j = 0; j < N; j++) {
            a[i][j] = (float)((i * 7 + j * 3) % 11) / 8.0f - 0.5f;
            b[i][j] = (float)((i * 5 + j * 2) % 13) / 16.0f + 0.25f;
        }
    matmul();
    for (i = 0; i < N; i++)
        tr += c[i][i];
    printf("matmul %.9g %.9g %.9g\n", (double)tr, (double)c[3][17], (double)c[N - 1][0]);
    nbody(60);
    for (i = 0; i < 5; i++)
        printf("body %d %.9g %.9g\n", i, (double)bs[i].x, (double)bs[i].y);
    mixed();
    return 0;
}
