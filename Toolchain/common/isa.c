/* The mnemonics of B32P4 that have a code, by table. */
#include <stddef.h>
#include <string.h>

#include "isa.h"

const Mnemonic mnemonics[] = {
    {"or", ALU_OPS, 0},
    {"and", ALU_OPS, 1},
    {"xor", ALU_OPS, 2},
    {"add", ALU_OPS, 3},
    {"sub", ALU_OPS, 4},
    {"shiftl", ALU_OPS, 5},
    {"shiftr", ALU_OPS, 6},
    {"not", ALU_OPS, 7},
    {"slt", ALU_OPS, 10},
    {"sltu", ALU_OPS, 11},
    {"load", ALU_OPS, 12},
    {"loadhi", ALU_OPS, 13},
    {"shiftrs", ALU_OPS, 14},

    {"mults", MULDIV_OPS, 0},
    {"multu", MULDIV_OPS, 1},
    {"multfp", MULDIV_OPS, 2},
    {"divs", MULDIV_OPS, 3},
    {"divu", MULDIV_OPS, 4},
    {"divfp", MULDIV_OPS, 5},
    {"mods", MULDIV_OPS, 6},
    {"modu", MULDIV_OPS, 7},
    {"mulshi", MULDIV_OPS, 14},
    {"multuhi", MULDIV_OPS, 15},

    {"read", READ_OPS, 0},
    {"readb", READ_OPS, 1},
    {"readh", READ_OPS, 2},
    {"readbu", READ_OPS, 5},
    {"readhu", READ_OPS, 6},

    {"write", WRITE_OPS, 0},
    {"writeb", WRITE_OPS, 1},
    {"writeh", WRITE_OPS, 2},

    {"beq", BRANCH_OPS, 0},
    {"bgt", BRANCH_OPS, 2},
    {"bgts", BRANCH_OPS, 3},
    {"bge", BRANCH_OPS, 4},
    {"bges", BRANCH_OPS, 5},
    {"bne", BRANCH_OPS, 8},
    {"blt", BRANCH_OPS, 10},
    {"blts", BRANCH_OPS, 11},
    {"ble", BRANCH_OPS, 12},
    {"bles", BRANCH_OPS, 13},
};

const int n_mnemonics = sizeof mnemonics / sizeof mnemonics[0];

int mnemonic_code(const char *name, int table) {
    int i;
    for (i = 0; i < n_mnemonics; i++) {
        if (mnemonics[i].table == table && strcmp(mnemonics[i].name, name) == 0) {
            return mnemonics[i].code;
        }
    }
    return -1;
}

const char *mnemonic_name(int table, unsigned long code) {
    int i;
    for (i = 0; i < n_mnemonics; i++) {
        if (mnemonics[i].table == table && (unsigned long)mnemonics[i].code == code) {
            return mnemonics[i].name;
        }
    }
    return NULL;
}
