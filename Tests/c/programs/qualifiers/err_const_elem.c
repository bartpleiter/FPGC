// error: assignment of read-only location
const int t[2] = { 1, 2 }; int main(void) { t[0] += 3; return t[0]; }
