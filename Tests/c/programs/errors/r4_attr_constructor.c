// error: attribute 'constructor' is not supported
static int v;
__attribute__((constructor)) static void init(void) { v = 1; }
int main(void) { return v; }
