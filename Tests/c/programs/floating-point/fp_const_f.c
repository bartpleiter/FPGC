/* The same with `f` constants and a cast only. gcc: exit status 8. */
int half(int v) { return (int)(v * 0.5f); }
int main(void) {
    int y = 7;
    return half(y) + (int)(y / 2.0f) + (y > 6.5f) + (int)(long long)(y * 0.25);
}
