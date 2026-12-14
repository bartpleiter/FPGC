// error: alignment of array elements is greater than element size
typedef char c4 __attribute__((aligned(4)));
c4 arr[3];
int main(void) { return sizeof arr; }
