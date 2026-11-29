#include "all.h"

B32p4Op b32p4_op[NOp] = {
#define O(op, t, x) [O##op] =
#define V(imm) { imm },
#include "../ops.h"
};

int b32p4_rsave[] = {
	R1, R2, R3,
	R4, R5, R6, R7,
	-1
};

int b32p4_rclob[] = {
	R8, R9, R10, R11,
	-1
};

#define RGLOB (BIT(R12) | BIT(R13) | BIT(R14) | BIT(R15))

static int
b32p4_memargs(int op)
{
	(void)op;
	return 0;
}

Target T_b32p4 = {
	.name = "b32p4",
	.gpr0 = R1,
	.km = Kw,
	.ngpr = NGPR,
	.fpr0 = 0,
	.nfpr = NFPR,
	.rglob = RGLOB,
	.nrglob = 4,
	.rsave = b32p4_rsave,
	.nrsave = {NGPS, NFPS},
	.retregs = b32p4_retregs,
	.argregs = b32p4_argregs,
	.memargs = b32p4_memargs,
	.abi0 = elimsb,
	.abi1 = b32p4_abi,
	.isel = b32p4_isel,
	.emitfn = b32p4_emitfn,
	.emitfin = b32p4_emitfin,
	.asloc = "L",
};

MAKESURE(b32p4_rsave_ok, sizeof b32p4_rsave == (NGPS+NFPS+1) * sizeof(int));
MAKESURE(b32p4_rclob_ok, sizeof b32p4_rclob == (NCLR+1) * sizeof(int));
