#include "all.h"

enum {
	SecText,
	SecData,
	SecBss,
};

/* B32P4 output is flat b32asm: no ELF sections or alignment directives.
 * A label is all a symbol needs in the assembler's single address space. */
void
emitlnk(char *n, Lnk *l, int s, FILE *f)
{
	(void)l;
	(void)s;
	if (n[0] == '"')
		return; /* anonymous string constant: no label needed */
	fprintf(f, "%s:\n", n);
}

void
emitfnlnk(char *n, Lnk *l, FILE *f)
{
	emitlnk(n, l, SecText, f);
}

/* b32asm has .dw (one 32-bit word) and .ds (a string). Bytes and halfwords
 * are packed into words, little-endian, four bytes or two halfwords per word. */
static uint32_t packed;
static int npacked;

static void
flushpacked(FILE *f)
{
	if (npacked) {
		fprintf(f, "  .dw %u\n", packed);
		packed = 0;
		npacked = 0;
	}
}

static void
emitzeros(uint64_t bytes, FILE *f)
{
	uint64_t words = (bytes + 3) / 4;

	while (words--)
		fprintf(f, "  .dw 0\n");
}

void
emitdat(Dat *d, FILE *f)
{
	static int64_t zero;

	switch (d->type) {
	case DStart:
		zero = 0;
		npacked = 0;
		packed = 0;
		break;
	case DEnd:
		flushpacked(f);
		if (zero != -1) {
			emitlnk(d->name, d->lnk, SecBss, f);
			emitzeros(zero, f);
		}
		break;
	case DZ:
		flushpacked(f);
		if (zero != -1)
			zero += d->u.num;
		else
			emitzeros(d->u.num, f);
		break;
	default:
		flushpacked(f);
		if (zero != -1) {
			emitlnk(d->name, d->lnk, SecData, f);
			if (zero > 0)
				emitzeros(zero, f);
			zero = -1;
		}
		if (d->isstr) {
			if (d->type != DB)
				err("strings only supported for 'b' currently");
			fprintf(f, "  .ds %s\n", d->u.str);
		} else if (d->isref) {
			if (d->u.ref.off)
				err("b32p4: nonzero data relocation offset unsupported");
			if (d->u.ref.name[0] == '"')
				err("b32p4: anonymous data references unsupported");
			fprintf(f, "  .dw %s\n", d->u.ref.name);
		} else switch (d->type) {
		case DB:
			packed |= (uint32_t)(d->u.num & 0xff) << (8 * npacked++);
			if (npacked == 4)
				flushpacked(f);
			break;
		case DH:
			packed |= (uint32_t)(d->u.num & 0xffff) << (16 * npacked++);
			if (npacked == 2)
				flushpacked(f);
			break;
		case DW:
			fprintf(f, "  .dw %"PRId64"\n", d->u.num);
			break;
		case DL:
			fprintf(f, "  .dw %u\n", (uint32_t)d->u.num);
			fprintf(f, "  .dw %u\n", (uint32_t)((uint64_t)d->u.num >> 32));
			break;
		default:
			err("b32p4: unsupported data type %d", d->type);
		}
		break;
	}
}

typedef struct Asmbits Asmbits;

struct Asmbits {
	char bits[16];
	int size;
	Asmbits *link;
};

static Asmbits *stash;

int
stashbits(void *bits, int size)
{
	Asmbits **pb, *b;
	int i;

	assert(size == 4 || size == 8 || size == 16);
	for (pb=&stash, i=0; (b=*pb); pb=&b->link, i++)
		if (size <= b->size)
		if (memcmp(bits, b->bits, size) == 0)
			return i;
	b = emalloc(sizeof *b);
	memcpy(b->bits, bits, size);
	b->size = size;
	b->link = 0;
	*pb = b;
	return i;
}

static void
emitfin(FILE *f, char *sec[3])
{
	Asmbits *b;
	char *p;
	int lg, i;
#ifndef QBE_BITS32
	double d;
#endif

	if (!stash)
		return;
	fprintf(f, "/* floating point constants */\n");
	for (lg=4; lg>=2; lg--)
		for (b=stash, i=0; b; b=b->link, i++) {
			if (b->size == (1<<lg)) {
				fprintf(f,
					".section %s\n"
					".p2align %d\n"
					"%sfp%d:",
					sec[lg-2], lg, T.asloc, i
				);
				for (p=b->bits; p<&b->bits[b->size]; p+=4)
					fprintf(f, "\n\t.int %"PRId32,
						*(int32_t *)p);
#ifndef QBE_BITS32
				if (lg <= 3) {
					if (lg == 2)
						d = *(float *)b->bits;
					else
						d = *(double *)b->bits;
					fprintf(f, " /* %f */\n\n", d);
				} else
#endif
					fprintf(f, "\n\n");
			}
		}
	while ((b=stash)) {
		stash = b->link;
		free(b);
	}
}

void
elf_emitfin(FILE *f)
{
	static char *sec[3] = { ".rodata", ".rodata", ".rodata" };

	emitfin(f ,sec);
	fprintf(f, ".section .note.GNU-stack,\"\",@progbits\n");
}

void
elf_emitfnfin(char *fn, FILE *f)
{
	fprintf(f, ".type %s, @function\n", fn);
	fprintf(f, ".size %s, .-%s\n", fn, fn);
}

void
macho_emitfin(FILE *f)
{
	static char *sec[3] = {
		"__TEXT,__literal4,4byte_literals",
		"__TEXT,__literal8,8byte_literals",
		".abort \"unreachable\"",
	};

	emitfin(f, sec);
}

/* b32asm has no debug directives. */
void
emitdbgfile(char *fn, FILE *f)
{
	(void)fn;
	(void)f;
}

void
emitdbgloc(uint line, uint col, FILE *f)
{
	(void)line;
	(void)col;
	(void)f;
}
