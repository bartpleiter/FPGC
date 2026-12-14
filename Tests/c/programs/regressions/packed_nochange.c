/* packed that changes no offset and no size is accepted */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { uint16_t next; uint16_t prev; } __attribute__((__packed__)) ptr_t;
typedef struct { union { ptr_t used; uint8_t data[4]; } u; } __attribute__((packed)) blk_t;
struct W { int a; short b; short c; } __attribute__((packed));
union U { int i; char c[4]; } __attribute__((__packed__));
static blk_t heap[3];
int main(void) {
    heap[1].u.used.next = 2;
    heap[1].u.used.prev = 0x1234;
    printf("%u %u %u %u\n", (unsigned)sizeof(ptr_t), (unsigned)sizeof(blk_t),
           (unsigned)sizeof(struct W), (unsigned)sizeof(union U));
    printf("%u %u %u\n", (unsigned)offsetof(ptr_t, prev),
           (unsigned)offsetof(struct W, b), (unsigned)offsetof(struct W, c));
    printf("%u %x %u\n", heap[1].u.used.next, heap[1].u.used.prev, heap[1].u.data[0]);
    return 0;
}
