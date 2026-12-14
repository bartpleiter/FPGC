/* A long long bit-field of width 1..31 read into a 64-bit value: C99 6.7.2.1 (bit-field of an
   integer type), 6.3.1.8 (usual arithmetic conversions). b32cc: "a wide register is left after
   legalize" (an internal error in b32cc/legal.c). */
typedef struct s { unsigned long long m : 3; } T;
T x;
int main(void) {
    unsigned long long v = x.m;
    return (int)v;
}
