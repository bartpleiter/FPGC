/* emit.c: the back end. Each function's
 * instructions go through the passes isel (IR to MIR), ralloc (the register
 * allocator), frame (frame objects to fp offsets, prologue and epilogue) and
 * expand (pseudos to instructions); the MIR is then printed. emit.c also writes
 * the file's sections and globals. */
#include "b32cc.h"
#include "mir.h"
#include <stdlib.h>
#include <string.h>

static void emit_func(const IrFunc *f, FILE *out) {
    MFunc *mf = isel_func(f);
    mir_verify(mf, "isel");
    if (mir_ra_check)
        mir_ra_record(mf); /* the provenance, before the rewrite */
    ra_graph(mf); /* the global allocator is the only one */
    mir_verify(mf, "ralloc"); /* no vregs, frame objects may stay */
    mir_ra_run(mf); /* after ralloc, before the frame pass */
    if (mir_sched) { /* the scheduler, after ralloc, before the frame pass */
        sched_func(mf);
        mir_verify(mf, "sched");
    }
    frame_func(mf);
    mir_verify(mf, "frame");
    expand_func(mf);
    mir_verify(mf, "expand");
    mir_print(mf, out);
    fputc('\n', out);
    mfunc_free(mf);
}

/* after a function's text is emitted, free its instruction chains, so their
 * memory goes back before the next function's isel. The operand strings are
 * shared with the symbol table; args/from belong to the instruction. */
static void insts_free(const IrFunc *f)
{
    for (Block *b = f->blocks; b; b = b->next) {
        for (IrInst *k = b->first; k;) {
            IrInst *nx = k->next;
            free(k->args);
            free(k->from);
            free(k);
            k = nx;
        }
        b->first = NULL;
        b->last = NULL;
    }
}

/* the file's object assembly for b32as -c: a .text
 * section per function, the file's globals in one .data, .bss or nothing (a zeroed or
 * tentative global goes to .bss with its size), string literals in .rodata, .global for
 * every defined name with external linkage, address constants as relocations
 * (.dw C_x+N). libc/crt0.asm is the entry. */
void emit_object(const IrProgram *prog, FILE *out) {
    mem_tag(MEM_ASM);
    for (IrFunc *f = prog->funcs; f; f = f->next) {
        if (!f->is_static)
            fprintf(out, "    .global C_%s\n", f->name);
        fprintf(out, "    .text C_%s\n", f->name);
        emit_func(f, out);
        insts_free(f);
    }
    for (IrGlobal *g = prog->globals; g; g = g->next) {
        /* the compiler's own names stay local: __sK string literals (expr.c), __lK_
         * static locals (decl.c, is_static too, but the check is the name's here) */
        int local = g->is_static || !strncmp(g->name, "__s", 3) || !strncmp(g->name, "__l", 3);
        if (!local)
            fprintf(out, "    .global C_%s\n", g->name);
        if (!g->init) {
            /* whole words: a 3-byte array still takes one */
            fprintf(out, "    .bss C_%s\nC_%s:\n    .zero %d\n", g->name, g->name, (g->size + 3) / 4);
            continue;
        }
        fprintf(out, "    .%s C_%s\nC_%s:\n", !strncmp(g->name, "__s", 3) ? "rodata" : "data",
                g->name, g->name);
        for (int i = 0; i < g->size; i += 4) {
            const Reloc *r = NULL;
            for (const Reloc *q = g->relocs; q; q = q->next)
                if (q->offset == i)
                    r = q;
            if (r) {
                if (r->addend)
                    fprintf(out, "    .dw C_%s%+d\n", r->sym, r->addend);
                else
                    fprintf(out, "    .dw C_%s\n", r->sym);
            } else {
                unsigned long w = 0;
                for (int k = 0; k < 4 && i + k < g->size; k++)
                    w |= (unsigned long)g->init[i + k] << (8 * k);
                fprintf(out, "    .dw 0x%08lX\n", w);
            }
        }
    }
}
