/* An object declared extern with an incomplete struct type, completed later.
 * C99 6.7p7 allows it (no definition here); gcc -std=c99 accepts it. The
 * FPGC libc's stdio.h declares its three standard streams this way (line 23). */
#include <stdio.h>

struct stdio_file;
extern struct stdio_file my_stream;
extern struct stdio_file *my_stream_ptr;

struct stdio_file {
    int n;
};

struct stdio_file my_stream = { 7 };
struct stdio_file *my_stream_ptr = &my_stream;

int main(void)
{
    printf("%d\n", my_stream_ptr->n);
    return 0;
}
