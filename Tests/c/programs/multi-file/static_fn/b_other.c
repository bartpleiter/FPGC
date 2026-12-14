static int helper(int x) { return x * 10; }
static int unused_counter = 0;
int b_call(int x) { unused_counter++; return helper(x) + unused_counter; }
