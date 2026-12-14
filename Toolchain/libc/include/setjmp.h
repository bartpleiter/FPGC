/* setjmp.h: non-local jumps (C99 7.13). An array type, as glibc's is, so that it
   decays to a pointer when it is passed and `typedef jmp_buf x;` stays legal C. */

#ifndef B32C_SETJMP_H
#define B32C_SETJMP_H

/* Eight words: r8, r9, r10, r11, then sp, fp, the return address, one spare. */
typedef unsigned int jmp_buf[8];

int setjmp(jmp_buf);
int longjmp(jmp_buf, int);

#endif