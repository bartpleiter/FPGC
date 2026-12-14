/* a global struct with long long bit-fields (991118-1): the folded init
   bytes must span the whole 8-byte unit, not just its low 4 */
struct T { long long int pad:12; long long int field:52; };
struct T g = {0x123, 0x123456789ABCDLL};
int main(void) {
    if (g.field != 0x123456789ABCDLL) return 1;
    if (g.pad != 0x123) return 2;
    return 0;
}
