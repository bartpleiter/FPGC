/* main.c: b32cc, a small C compiler for the b32.
 * Usage:
 *   b32cc FILE -o OUT     compiles one .c file to assembly for b32as -c, to OUT or stdout
 *   b32cc -E FILE         the preprocessed tokens
 *   b32cc --ir FILE       lex, parse, lower, and print the IR to stdout.
 *   b32cc --ir-legal FILE the IR after legalize.
 *   b32cc --mir FILE      the MIR of all functions, in the printer's form, with -I as
 *                         when compiling.
 *   --no-verify           the MIR verifier runs not. */
#include "b32cc.h"
#include "mir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void) {
    fprintf(stderr, "usage: b32cc [-E] FILE [-o OUT] [-I DIR]... [-D NAME[=VALUE]]...\n"
                    "       b32cc --tokens FILE | b32cc --ir FILE | b32cc --ir-legal FILE | b32cc --mir FILE\n"
                    "       (--verify: the IR and MIR verifiers run; they run not by default)\n"
                    "       (--ra-check: verify the allocation; --ra-fault=read:N: Nth reg read uses r12)\n"
                    "       (scheduling on by default: --no-sched off, --sched the same as the default)\n");
    exit(2);
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f)
        fatal("cannot open %s", path);
    if (fseek(f, 0, SEEK_END) || (long)(size_t)0 > (long)fseek(f, 0, SEEK_END)
        || (size_t)ftell(f) == (size_t)-1)
        fatal("cannot seek %s", path);
    long len = ftell(f);
    rewind(f);
    char *buf = xcalloc(1, (size_t)len + 1);
    if (len && fread(buf, 1, (size_t)len, f) != (size_t)len)
        fatal("cannot read %s", path);
    fclose(f);
    buf[len] = 0;
    return buf;
}

/* -E: the preprocessed tokens, by their spelling; a token with at_bol starts a new line, the
 * others follow after one space. */
static void print_pp(Token *toks) {
    int first = 1;
    for (; toks->kind != TK_EOF; toks = toks->next) {
        if (!first) {
            if (toks->at_bol)
                printf("\n");
            else
                printf(" ");
        }
        printf("%.*s", toks->len, toks->loc);
        first = 0;
    }
    printf("\n");
}

/* The lexer's dump: one line per token, then eof. */
static void dump_tokens(Token *toks, FILE *out) {
    for (Token *t = toks; ; t = t->next) {
        switch (t->kind) {
        case TK_IDENT:
            fprintf(out, "%d:%d ident %.*s\n", t->line, t->col, t->len, t->loc);
            break;
        case TK_KEYWORD:
            fprintf(out, "%d:%d keyword %.*s\n", t->line, t->col, t->len, t->loc);
            break;
        case TK_NUM:
            fprintf(out, "%d:%d num %.*s %llu\n", t->line, t->col, t->len, t->loc,
                    (unsigned long long)t->val);
            break;
        case TK_CHAR:
            fprintf(out, "%d:%d char %.*s %d\n", t->line, t->col, t->len, t->loc,
                    (int)t->val);
            break;
        case TK_STR:
            fprintf(out, "%d:%d str %.*s\n", t->line, t->col, t->len, t->loc);
            break;
        case TK_PUNCT:
            fprintf(out, "%d:%d punct %.*s\n", t->line, t->col, t->len, t->loc);
            break;
        case TK_EOF:
            fprintf(out, "%d:%d eof\n", t->line, t->col);
            return;
        }
    }
}

/* the translation unit: lexed, preprocessed and parsed, and returned as its
 * file-scope object list. */
static Token *unit_toks; /* the unit's token list, freed after lower */

/* 6.9.2p2-3: at the end of the translation unit a tentative definition (a non-extern
 * declaration with no initializer) of an incomplete array gets one element. */
static void complete_tentative_arrays(Obj *objs) {
    for (Obj *o = objs; o; o = o->next)
        if (!o->is_function && !o->is_extern && !o->is_definition &&
            o->ty->kind == TY_ARRAY && o->ty->unsized)
            o->ty = array_of(o->ty->base, 1);
    /* C99 6.9.2p2: a tentative definition not defined elsewhere is the
     * definition at the end of the unit, and its type must be complete by then
     * (decl.c lets a tentative definition of an incomplete type through,
     * to be completed later in the unit) */
    for (Obj *o = objs; o; o = o->next)
        if (!o->is_function && !o->is_extern && !o->is_definition &&
            !is_complete_ty(o->ty))
            error_at(o->tok, "variable '%s' has incomplete type", o->name);
}

static Obj *compile_unit(const char *path, const char *src) {
    pp_reset();
    mem_tag(MEM_TOKENS); /* --mem-stats tags */
    Token *toks = lex(path, src);
    if (mem_stats_on) fprintf(stderr, "unit %s: after lex %llu\n", path, mem_live_bytes(MEM_TOKENS));
    toks = preprocess(toks); /* between the lexer and the parser */
    if (mem_stats_on) fprintf(stderr, "unit %s: after pp %llu\n", path, mem_live_bytes(MEM_TOKENS));
    tok_pool_drain(); /* the raw lexed structs the pp copies replaced are
                         dead; their memory back to the OS, not the pool */
    parser_reset();
    mem_tag(MEM_AST);
    Obj *o = parse(toks);
    complete_tentative_arrays(o);
    if (mem_stats_on) fprintf(stderr, "unit %s: after parse %llu\n", path, mem_live_bytes(MEM_TOKENS));
    /* AST nodes keep Token* for errors (b32cc.h:124,226), and lower() reads
     * them too, so the chain dies after lower(); everything in it that
     * is no longer reachable from the AST goes back to the pool here. */
    unit_toks = toks = tok_sweep(o, toks);
    if (mem_stats_on) fprintf(stderr, "unit %s: after sweep %llu\n", path, mem_live_bytes(MEM_TOKENS));
    tok_pool_drain(); /* the sweep's structs go back to the OS too */
    return o;
}

/* after lower() the IR owns everything it needs (names, init bytes, relocs,
 * blocks); the Obj and Node trees are dead. Frees the structs only: not the shared
 * name strings, interned types, tokens, or IR-owned blocks. Skips args (a switch's
 * args are a CRef chain) and init_tree (may share nodes with the statement tree).
 * Params are the same nodes as in locals, so only the locals chain is walked. */
/* a node's args chain and the initializer trees (ND_INIT, ND_COMPLIT):
 * one Initializer per subobject, so a big static array's tree is the AST's
 * largest part; the trees die with the unit too. */
void node_free(Node *n);
/* The Initializer's own `expr` Node must NOT be freed here: a scalar's
 * initializer node is also reachable from the statement tree (decl.c puts the
 * same node in the Initializer and in the ND_INIT/assignment), and freeing it
 * here is a use-after-free (bus error). Children are private. */
static void init_free(Initializer *in) {
    if (!in)
        return;
    for (int i = 0; i < in->nchildren; i++)
        init_free(in->children[i]);
    free(in->children);
    free(in);
}

/* a whole initializer tree that is discarded after its bytes were folded
 * (a global's): unlike init_free, its expr tree belongs to it alone. */
void init_tree_free(Initializer *in) {
    if (!in)
        return;
    for (int i = 0; i < in->nchildren; i++)
        init_tree_free(in->children[i]);
    free(in->children);
    node_free(in->expr);
    free(in);
}

void node_free(Node *n) {
    while (n) {
        Node *next = n->next;
        node_free(n->lhs); node_free(n->rhs);
        node_free(n->cond); node_free(n->then); node_free(n->els);
        node_free(n->init); node_free(n->inc); node_free(n->body);
        init_free(n->init_tree);
        /* args is a Node chain on a call (expr.c) -- it leaked, the AST's
         * biggest part. On a switch it is a CRef chain (stmt.c): free the CRefs,
         * their case nodes stay in the statement list. */
        if (n->kind == ND_CALL)
            node_free(n->args);
        else if (n->kind == ND_SWITCH) {
            struct CRef *cr = (struct CRef *)n->args;
            while (cr) {
                struct CRef *nx = cr->next;
                free(cr);
                cr = nx;
            }
        }
        free(n);
        n = next;
    }
}

void obj_free(Obj *o) {
    while (o) {
        Obj *next = o->next;
        node_free(o->body);
        if (o->locals)
            obj_free(o->locals); /* parameters are among these nodes */
        else if (o->params)
            obj_free(o->params); /* a prototype's params, else they leak */
        free(o);
        o = next;
    }
}

/* the file, lexed, preprocessed, parsed and lowered to IR */
static IrProgram *compile_file(const char *path) {
    mem_tag(MEM_AST); /* the types come first */
    types_init();
    char *src = read_file(path);
    Obj *u = compile_unit(path, src);
    mem_tag(MEM_IR);
    IrProgram *prog = lower(u);
    Token *tl = unit_toks; /* the tokens and the AST are dead now */
    unit_toks = NULL;
    free_tok_strings(tl);
    lex_text_free(); /* the spliced texts die with the tokens in them */
    free(src); /* the source text is only read by lex */
    if (mem_stats_on) fprintf(stderr, "unit %s: after free toks %llu\n", path, mem_live_bytes(MEM_TOKENS));
    obj_free(u);
    pp_reset(); /* the macro table dies now, not at exit */
    mem_dump("after unit");
    ty_gc_free(); /* nothing past this point reads Type */
    return prog;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--tokens")) {
        char *src = read_file(argv[2]);
        dump_tokens(lex(argv[2], src), stdout);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ir")) {
        ir_dump(compile_file(argv[2]), stdout);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ir-legal")) {
        IrProgram *prog = compile_file(argv[2]);
        legalize(prog);
        ir_dump(prog, stdout);
        return 0;
    }
    /* b32cc [-E] [-I DIR]... [-D NAME[=VALUE]]... FILE [-o OUT]; the options and the file
     * may be in any order; the other modes above keep their fixed forms. */
    int e_mode = 0, mir_mode = 0, ir_mode = 0; /* --ir-after PASS: the IR after PASS, then stop */
    const char *mir_after = NULL, *ir_after = NULL;
    const char *out = NULL;
    const char *file = NULL;
    char **dirs = NULL;
    int n_dirs = 0;
    char **defines = NULL;
    int n_defines = 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-E")) {
            e_mode = 1;
        } else if (!strcmp(a, "--mem-stats")) { /* the memory report at exit */
            mem_stats_on = 1;
        } else if (!strcmp(a, "--mir")) {
            mir_mode = 1;
        } else if (!strcmp(a, "--mir-after")) {
            if (i + 1 == argc)
                usage();
            mir_mode = 1;
            mir_after = argv[++i];
        } else if (!strcmp(a, "--ir-after")) {
            if (i + 1 == argc)
                usage();
            ir_mode = 1;
            ir_after = argv[++i];
        } else if (!strcmp(a, "--no-verify")) {
            mir_no_verify = 1;
            opt_no_verify = 1; /* the IR verifier runs not */
        } else if (!strcmp(a, "--verify")) {
            mir_no_verify = 0; /* the verifiers are debug checks, off by default */
            opt_no_verify = 0;
        } else if (!strcmp(a, "--ir-trace")) {
            ir_trace = 1; /* mem2reg's trace lines to stderr */
        } else if (!strcmp(a, "-o")) {
            if (i + 1 == argc)
                usage();
            out = argv[++i];
        } else if (!strcmp(a, "-I")) {
            if (i + 1 == argc)
                usage();
            dirs = realloc(dirs, (size_t)(++n_dirs) * sizeof *dirs);
            if (!dirs)
                fatal("out of memory");
            dirs[n_dirs - 1] = (char *)argv[++i];
        } else if (!strncmp(a, "--ralloc=", 9)) {
            /* the graph allocator is the only one; the switch stays
             * accepted (old command lines), and does nothing */
            if (strcmp(a + 9, "graph"))
                usage();
        } else if (!strcmp(a, "--ra-dump")) {
            mir_ra_dump = 1; /* the interference graph */
        } else if (!strcmp(a, "--ra-check")) {
            mir_ra_check = 1; /* the allocation checker */
        } else if (!strcmp(a, "--sched")) {
            mir_sched = 1; /* the post-RA scheduler, on by default */
        } else if (!strcmp(a, "--no-sched")) {
            mir_sched = 0;
        } else if (!strncmp(a, "--unroll=", 9)) {
            opt_unroll = atoi(a + 9); /* the factor small counted loops unroll by */
            if (opt_unroll != 0 && opt_unroll != 2 && opt_unroll != 4)
                usage();
        } else if (!strncmp(a, "--ra-fault=", 11)) {
            mir_ra_fault = a + 11; /* read:N */
            mir_ra_check = 1;
        } else if (!strncmp(a, "-O", 2) && a[2] >= '0' && a[2] <= '9') {
            opt_level = atoi(a + 2);
            if (opt_level < 0 || opt_level > 1)
                usage();
        } else if (!strncmp(a, "--skip=", 7)) {
            opt_skip = a + 7;
            for (const char *s = opt_skip; *s; ) {
                const char *e = s;
                while (*e && *e != ',')
                    e++;
                char name[64];
                if (e - s <= 0 || (size_t)(e - s) >= sizeof name) /* each name must be a -O1 pass */
                    usage();
                memcpy(name, s, (size_t)(e - s));
                name[e - s] = 0;
                if (opt_pass(name) < 0)
                    usage();
                s = *e ? e + 1 : e;
            }
        } else if (!strncmp(a, "--opt-limit=", 12)) {
            opt_limit = atoi(a + 12);
            if (opt_limit < 0)
                usage();
        } else if (a[0] == '-' && a[1] == 'D') {
            if (a[2] == 0)
                usage();
            defines = realloc(defines, (size_t)(++n_defines) * sizeof *defines);
            if (!defines)
                fatal("out of memory");
            defines[n_defines - 1] = (char *)(a + 2); /* NAME[=VALUE]; =VALUE may be empty */
        } else if ((a[0] == '-' && a[1] != 0) || file) {
            usage();
        } else {
            file = a;
        }
    }
    if (!file || ((e_mode || mir_mode) && out))
        usage(); /* -E and --mir go to stdout */
    pp_set_options(dirs, n_dirs, defines, n_defines);
    if (e_mode) {
        print_pp(preprocess(lex(file, read_file(file))));
        return 0;
    }
    IrProgram *prog = compile_file(file);
    legalize(prog); /* between lower and emit */
    if (ir_mode) {
        int upto;
        if (!strcmp(ir_after, "legal"))
            upto = 0;
        else if ((upto = opt_pass(ir_after) + 1) <= 0) { /* no such pass */
            fprintf(stderr, "b32cc: error: unknown pass '%s'; valid passes: legal", ir_after);
            for (int p = 0; opt_pass_names[p]; p++)
                fprintf(stderr, " %s", opt_pass_names[p]);
            fputc('\n', stderr);
            exit(1);
        }
        if (upto > 0 && opt_level < 1) /* with -O0 only "legal" */
            usage();
        int n = 0;
        for (IrFunc *f = prog->funcs; f; f = f->next) {
            if (opt_limit >= 0 && n++ >= opt_limit)
                break;
            ir_cfg(f); /* the dump's control flow line */
            opt_run(f, upto);
            ir_cfg(f); /* the passes' changes (a dropped block, an entry in front) */
        }
        ir_dump_cfg(prog, stdout);
        return 0;
    }
    opt_program(prog); /* the IR passes, and the verifier after legal */
    mem_dump("after opt_program");
    if (mir_mode) { /* the MIR of all functions after the last pass (--mir-after's) */
        mir_dump(prog, mir_after, stdout);
        return 0;
    }
    mem_dump("before emit");
    if (out) {
        FILE *f = fopen(out, "w");
        if (!f)
            fatal("cannot open %s", out);
        emit_object(prog, f);
        if (fclose(f))
            fatal("cannot write %s", out);
    } else {
        emit_object(prog, stdout);
    }
    if (mem_stats_on)
        mem_report();
    return 0;
}
