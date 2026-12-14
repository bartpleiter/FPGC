/* setjmp.c: non-local jumps (C99 7.13).
   A routine that moves the machine's registers cannot be written in C: b32cc has no
   inline assembly. So the two routines live here as the instruction words they are, in
   static arrays, and are called through a function pointer. Every word is the encoding
   of the instruction commented beside it; they came from assembling this text with
   b32as/b32as and reading it back with b32objdump/b32objdump -d, so that the encodings are
   the assembler's and not ones typed by hand.
   The routines are entered the way an assembly routine is called (the calling
   convention): the arguments in r4 and up, the result in r1, the return
   address in r15, and the operands are written destination last, so `or r5 r0 r1` puts
   r5 in r1.

   C_setjmp is called with the buffer in r4. The wrapper that calls it has a frame of
   its own, and by the frame convention the caller's return address lies at [fp-4] and
   the caller's fp at [fp-8], the caller's sp being fp itself. So the caller's state is
   reached through r14, and the registers r8 to r11 pass through the wrapper untouched,
   because the wrapper uses none of them and so never saves anything over them.
*/

#include "setjmp.h"

/* int setjmp_code(jmp_buf b): the buffer is b, in r4. */
static const unsigned int sj_setjmp_code[11] = {
    0xd0000480,  /* write 0 r4 r8      b[0] = r8  */
    0xd0004490,  /* write 4 r4 r9      b[1] = r9  */
    0xd00084a0,  /* write 8 r4 r10     b[2] = r10 */
    0xd000c4b0,  /* write 12 r4 r11    b[3] = r11 */
    0xefffce05,  /* read -4 r14 r5     r5 = the caller's return address */
    0xefff8e06,  /* read -8 r14 r6     r6 = the caller's fp */
    0xd00104e0,  /* write 16 r4 r14    b[4] = the caller's sp (fp) */
    0xd0014450,  /* write 20 r4 r5     b[5] = the caller's return address */
    0xd0018460,  /* write 24 r4 r6     b[6] = the caller's fp */
    0x00000001,  /* or r0 r0 r1        the result is 0 */
    0x800000f0,  /* jumpr 0 r15        return */
};

/* int longjmp_code(jmp_buf b, int v): the buffer in r4, the value in r5. */
static const unsigned int sj_longjmp_code[9] = {
    0xe001840e,  /* read 24 r4 r14     r14 = the caller's fp */
    0xe001040d,  /* read 16 r4 r13     r13 = the caller's sp */
    0xe001440f,  /* read 20 r4 r15     r15 = the caller's return address */
    0xe000c40b,  /* read 12 r4 r11 */
    0xe000840a,  /* read 8 r4 r10 */
    0xe0004409,  /* read 4 r4 r9 */
    0xe0000408,  /* read 0 r4 r8 */
    0x00000501,  /* or r5 r0 r1        the result is v */
    0x800000f0,  /* jumpr 0 r15        go to the caller's return address */
};

typedef int (*sj_run)(jmp_buf, int);

/* The two words a call needs: the address of the routine and the buffer. A union keeps
   the conversion from an address to a function pointer inside one object. */
static sj_run sj_at(const unsigned int *code) {
  union { const unsigned int *p; sj_run f; } u;
  u.p = code;
  return u.f;
}

int setjmp(jmp_buf b) {
  return sj_at(sj_setjmp_code)(b, 0);
}

int longjmp(jmp_buf b, int v) {
  return sj_at(sj_longjmp_code)(b, v ? v : 1); /* C99: longjmp(b, 0) makes setjmp return 1 */
}