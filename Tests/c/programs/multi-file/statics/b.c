static int count = 7;
static int helper(int x) { return x * count; }
int b_value(void) { return ++count; }
int b_helper(int x) { return helper(x); }
