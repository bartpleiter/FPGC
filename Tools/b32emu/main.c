/* b32emu: the B32P4 emulator. Command line, images, trace, final output. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "cpu.h"

static const char *usage =
    "usage: b32emu --rom FILE [--sdram FILE] [--hardware] [--trace FILE] [--profile FILE] [--max-steps N]"
    " [--interrupt N@S]... [--reset-at S]... [--devices] [--io-ram] [--cycles] [--boot-rom-ends]"
    " [--l1i-lines N] [--l1d-lines N] [--perfect-caches]"
    " [--uart-input FILE@S]... [--uart-output FILE] [--fill BYTE] [--uninit N]\n";

static void die_usage(void)
{
    fputs(usage, stderr);
    exit(2);
}

static uint32_t load_word(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/* Load a little-endian word image at the start of a memory; its length in bytes. */
static size_t load_image(uint8_t *mem, size_t mem_size, const char *what, const char *path)
{
    FILE *f = fopen(path, "rb");
    uint8_t *data;
    size_t len, i;
    if (!f) {
        fprintf(stderr, "b32emu: cannot open %s: %s\n", path, strerror(errno));
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    len = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len > mem_size) {
        fprintf(stderr, "b32emu: the %s image is %zu bytes, larger than the %zu-byte %s\n",
                path, len, mem_size, what);
        exit(2);
    }
    data = calloc(1, len + 3); /* the last word is padded with zeros */
    if (!data || (len > 0 && fread(data, 1, len, f) != len)) {
        fprintf(stderr, "b32emu: cannot read %s\n", path);
        exit(2);
    }
    fclose(f);
    for (i = 0; i < len; i += 4) {
        uint32_t w = load_word(data + i);
        memcpy(mem + i, &w, 4);
    }
    free(data);
    return len;
}

/* Create the parent directories of path, as b32sim's mkdir(parents=True). */
static void mkdirs_parent(const char *path)
{
    char copy[4096];
    char *slash;
    strcpy(copy, path);
    for (slash = strrchr(copy, '/'); slash; slash = strrchr(copy, '/')) {
        *slash = '\0';
        if (*copy)
            (void)mkdir(copy, 0777);
    }
}

/* --profile: per instruction address, the steps retired
   there and, with --cycles, the cycles since the step before. Open addressing on pc. */
#define PROF_SLOTS (1u << 20)
static struct { uint32_t pc; uint32_t used; uint64_t count, cycles; } *prof;
static uint32_t prof_last;

static void profile_add(uint32_t pc, uint32_t cycles)
{
    if (!prof && !(prof = calloc(PROF_SLOTS, sizeof *prof))) {
        fprintf(stderr, "b32emu: out of memory for --profile\n");
        exit(1);
    }
    uint32_t h = (pc >> 2) * 2654435761u & (PROF_SLOTS - 1);
    while (prof[h].used && prof[h].pc != pc)
        h = (h + 1) & (PROF_SLOTS - 1);
    prof[h].used = 1;
    prof[h].pc = pc;
    prof[h].count++;
    prof[h].cycles += cycles;
}

static void profile_write(const char *path)
{
    mkdirs_parent(path);
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "b32emu: cannot open %s: %s\n", path, strerror(errno));
        exit(1);
    }
    for (uint32_t i = 0; prof && i < PROF_SLOTS; i++)
        if (prof[i].used)
            fprintf(f, "%08x %llu %llu\n", prof[i].pc, (unsigned long long)prof[i].count,
                    (unsigned long long)prof[i].cycles);
    fclose(f);
}

int main(int argc, char **argv)
{
    Machine m;
    const char *rom_path = NULL, *sdram_path = NULL, *trace_path = NULL,
               *uart_out_path = NULL, *profile_path = NULL;
    int hardware = 0, devices = 0, io_ram = 0, cycles_on = 0, boot_rom_ends = 0;
    int l1i_lines = CYCLES_LINES, l1d_lines = CYCLES_LINES; /* the caches' lines */
    int perfect_caches = 0; /* every SDRAM access hits the L1 caches (only with --cycles) */
    int fill = 0, uninit = 0; /* --fill: SDRAM's byte before the image; --uninit: reports */
    long max_steps = 1000000;
    FILE *trace = NULL;
    static char trace_buf[1 << 20];
    Retired r;
    uint8_t *reset_at = NULL, *edge_at = NULL, *uart_at = NULL; /* per step */
    static long pending_resets[1024];
    static struct { long at; uint8_t bits; } pending_edges[1024];
    static struct { long at; const char *path; const uint8_t *data; size_t len; }
        pending_uarts[1024];
    int n_resets = 0, n_edges = 0, n_uarts = 0;
    int i;
    long steps = 0;
    const char *error = NULL;
    uint8_t io_levels = 0; /* the device interrupt levels, after the last tick */

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--rom") == 0) {
            if (++i >= argc)
                die_usage();
            rom_path = argv[i];
        }
        else if (strcmp(argv[i], "--sdram") == 0) {
            if (++i >= argc)
                die_usage();
            sdram_path = argv[i];
        }
        else if (strcmp(argv[i], "--hardware") == 0)
            hardware = 1;
        else if (strcmp(argv[i], "--boot-rom-ends") == 0)
            boot_rom_ends = 1;
        else if (strcmp(argv[i], "--trace") == 0) {
            if (++i >= argc)
                die_usage();
            trace_path = argv[i];
        }
        else if (strcmp(argv[i], "--profile") == 0) {
            if (++i >= argc)
                die_usage();
            profile_path = argv[i];
        }
        else if (strcmp(argv[i], "--max-steps") == 0) {
            char *end;
            long v;
            if (++i >= argc)
                die_usage();
            v = strtol(argv[i], &end, 10);
            if (*end || v < 0)
                die_usage();
            max_steps = v;
        }
        else if (strcmp(argv[i], "--interrupt") == 0) {
            char *end, *at;
            long n, s;
            if (++i >= argc || (at = strchr(argv[i], '@')) == NULL)
                die_usage();
            *at = '\0';
            n = strtol(argv[i], &end, 10);
            s = strtol(at + 1, &end, 10);
            if (*end || n < 1 || n > NUM_INTERRUPTS)
                die_usage();
            if (s < 0)
                die_usage();
            if (n_edges == (int)(sizeof pending_edges / sizeof pending_edges[0]))
                die_usage();
            pending_edges[n_edges].at = s;
            pending_edges[n_edges].bits = (uint8_t)(1 << (n - 1));
            n_edges++;
        }
        else if (strcmp(argv[i], "--reset-at") == 0) {
            char *end;
            long s;
            if (++i >= argc)
                die_usage();
            s = strtol(argv[i], &end, 10);
            if (*end || s < 0)
                die_usage();
            if (n_resets == (int)(sizeof pending_resets / sizeof pending_resets[0]))
                die_usage();
            pending_resets[n_resets++] = s;
        }
        else if (strcmp(argv[i], "--devices") == 0)
            devices = 1;
        else if (strcmp(argv[i], "--io-ram") == 0)
            io_ram = 1;
        else if (strcmp(argv[i], "--cycles") == 0)
            cycles_on = 1;
        else if (strcmp(argv[i], "--l1i-lines") == 0 ||
                 strcmp(argv[i], "--l1d-lines") == 0) {
            char *end;
            long v;
            int *dst = argv[i][4] == 'i' ? &l1i_lines : &l1d_lines;
            if (++i >= argc)
                die_usage();
            v = strtol(argv[i], &end, 10);
            if (*end || v < 8 || v > CYCLES_MAX_LINES || (v & (v - 1)))
                die_usage();
            *dst = (int)v;
        }
        else if (strcmp(argv[i], "--perfect-caches") == 0)
            perfect_caches = 1;
        else if (strcmp(argv[i], "--fill") == 0) {
            if (++i >= argc)
                die_usage();
            fill = (int)strtol(argv[i], NULL, 0) & 0xFF;
        }
        else if (strcmp(argv[i], "--uninit") == 0) {
            if (++i >= argc)
                die_usage();
            uninit = atoi(argv[i]);
        }
        else if (strcmp(argv[i], "--uart-input") == 0) {
            char *end, *at;
            long s;
            if (++i >= argc || (at = strchr(argv[i], '@')) == NULL)
                die_usage();
            *at = '\0';
            s = strtol(at + 1, &end, 10);
            if (*end || s < 0)
                die_usage();
            if (n_uarts == (int)(sizeof pending_uarts / sizeof pending_uarts[0]))
                die_usage();
            pending_uarts[n_uarts].at = s;
            pending_uarts[n_uarts].path = argv[i];
            n_uarts++;
        }
        else if (strcmp(argv[i], "--uart-output") == 0) {
            if (++i >= argc)
                die_usage();
            uart_out_path = argv[i];
        }
        else
            die_usage();
    }
    if (!rom_path)
        die_usage();
    if (n_uarts || uart_out_path)
        devices = 1; /* the UART's bytes only exist with the devices on */
    if (io_ram && devices) {
        fputs("b32emu: --io-ram and --devices are both on\n", stderr);
        fputs(usage, stderr);
        exit(2);
    }

    machine_init(&m, !hardware);
    m.cycles_on = cycles_on;
    cycles_set_lines(&m.cycles, l1i_lines, l1d_lines); /* only with --cycles */
    m.cycles.perfect_caches = perfect_caches;
    if (cycles_on) {
        /* The RTL testbench poisons the register file with 0xDEAD0000 | n so that a
           read of an unwritten register shows in the trace; match it. */
        for (int n = 1; n < 16; n++)
            m.r[n] = 0xDEAD0000u | (uint32_t)n;
    }
    m.sdram = calloc(1, SDRAM_SIZE);
    if (!m.sdram) {
        fputs("b32emu: out of memory\n", stderr);
        exit(1);
    }
    if (fill)
        memset(m.sdram, fill, SDRAM_SIZE);
    if (uninit > 0) {
        m.sdram_set = calloc(1, SDRAM_SIZE / 8);
        if (!m.sdram_set) {
            fputs("b32emu: out of memory\n", stderr);
            exit(1);
        }
        m.uninit_left = uninit;
    }
    if (io_ram) {
        m.io_ram = calloc(1, IO_SIZE);
        if (!m.io_ram) {
            fputs("b32emu: out of memory\n", stderr);
            exit(1);
        }
    }
    if (devices) {
        m.devices = calloc(1, sizeof *m.devices);
        if (!m.devices) {
            fputs("b32emu: out of memory\n", stderr);
            exit(1);
        }
    }
    load_image(m.rom, ROM_SIZE, "ROM", rom_path);
    if (sdram_path) {
        size_t len = load_image(m.sdram, SDRAM_SIZE, "SDRAM", sdram_path);
        if (m.sdram_set) /* the image counts as written, its last word whole */
            for (size_t k = 0; k < ((len + 3) & ~(size_t)3); k++)
                m.sdram_set[k >> 3] |= (uint8_t)(1u << (k & 7));
    }
    for (i = 0; i < n_uarts; i++) {
        /* The incoming bytes, read once at the start, not per step. */
        FILE *f = fopen(pending_uarts[i].path, "rb");
        long len;
        uint8_t *data;
        if (!f) {
            fprintf(stderr, "b32emu: cannot open %s: %s\n", pending_uarts[i].path,
                    strerror(errno));
            exit(2);
        }
        fseek(f, 0, SEEK_END);
        len = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (len < 0 || !(data = malloc(len ? (size_t)len : 1)) ||
            (len > 0 && fread(data, 1, (size_t)len, f) != (size_t)len)) {
            fprintf(stderr, "b32emu: cannot read %s\n", pending_uarts[i].path);
            exit(2);
        }
        fclose(f);
        pending_uarts[i].data = data;
        pending_uarts[i].len = (size_t)len;
    }

    /* Nothing scheduled: no per-step arrays, and the loop can be a plain one. */
    int no_events = !cycles_on && n_resets == 0 && n_edges == 0 && n_uarts == 0;
    if (!no_events) {
        /* One byte per step, so the per-step work stays a test and a load. */
        reset_at = calloc((size_t)max_steps, 1);
        edge_at = calloc((size_t)max_steps, 1);
        uart_at = calloc((size_t)max_steps, 1);
        if (!reset_at || !edge_at || !uart_at) {
            fputs("b32emu: out of memory\n", stderr);
            exit(1);
        }
    }
    /* With --cycles, the interrupts and resets are in cycles: the edges go
       to the machine, which makes them pending by the cycle; the resets to cyc_resets. */
    static uint32_t irq_at[1024], cyc_resets[1024];
    static uint8_t irq_bits[1024];
    int n_cyc_resets = 0, ri = 0;
    if (cycles_on) {
        for (i = 0; i < n_edges; i++) { /* sorted by cycle (insertion, few) */
            int k = i;
            while (k > 0 && irq_at[k - 1] > (uint32_t)pending_edges[i].at) {
                irq_at[k] = irq_at[k - 1];
                irq_bits[k] = irq_bits[k - 1];
                k--;
            }
            irq_at[k] = (uint32_t)pending_edges[i].at;
            irq_bits[k] = pending_edges[i].bits;
        }
        m.irq_at = irq_at;
        m.irq_bits = irq_bits;
        m.irq_n = n_edges;
        for (i = 0; i < n_resets; i++) {
            int k = i;
            while (k > 0 && cyc_resets[k - 1] > (uint32_t)pending_resets[i]) {
                cyc_resets[k] = cyc_resets[k - 1];
                k--;
            }
            cyc_resets[k] = (uint32_t)pending_resets[i];
        }
        n_cyc_resets = n_resets;
    }
    else {
        for (i = 0; i < n_resets; i++)
            if (pending_resets[i] < max_steps)
                reset_at[pending_resets[i]] = 1;
        for (i = 0; i < n_edges; i++)
            if (pending_edges[i].at < max_steps)
                edge_at[pending_edges[i].at] |= pending_edges[i].bits;
    }
    static Machine snap;
    static uint8_t snap_io[IO_SIZE];
    for (i = 0; i < n_uarts; i++)
        if (pending_uarts[i].at < max_steps)
            uart_at[pending_uarts[i].at] = 1;

    if (trace_path) {
        mkdirs_parent(trace_path);
        trace = fopen(trace_path, "w");
        if (!trace) {
            fprintf(stderr, "b32emu: cannot open %s: %s\n", trace_path, strerror(errno));
            exit(2);
        }
        setvbuf(trace, trace_buf, _IOFBF, sizeof trace_buf);
    }

    /* Computed here, after the --trace file is open. */
    int plain = no_events && !trace && !profile_path && !m.devices && !m.sdram_set && !boot_rom_ends;
    if (plain) {
        /* No trace, no --cycles, no devices, no resets, edges or UART bytes anywhere:
           the step is the whole loop, and the interrupts can never become pending. */
        steps = machine_run(&m, max_steps);
        if (m.error[0])
            error = m.error;
    }
    else
        while (steps < max_steps) {
        /* The reset first, then the interrupt edges, then the UART's bytes.
           With nothing scheduled the arrays are NULL and these are not run. */
        if (reset_at && reset_at[steps]) {
            machine_reset(&m);
            if (m.devices) {
                devices_reset(m.devices); /* the devices reset too */
                io_levels = 0;
            }
            memset(m.sdram, fill, SDRAM_SIZE);
            if (sdram_path)
                load_image(m.sdram, SDRAM_SIZE, "SDRAM", sdram_path);
        }
        if (edge_at)
            m.pending |= edge_at[steps];
        if (uart_at && uart_at[steps])
            for (i = 0; i < n_uarts; i++)
                if (pending_uarts[i].at == steps)
                    devices_uart_input(m.devices, pending_uarts[i].data,
                                       pending_uarts[i].len);
        /* With --cycles and a reset ahead: a step may still be in the pipeline at the
           reset. Keep a copy, and run the step: if it would retire in the cycle after
           the reset, it committed but has no trace line; later, it never ran. */
        int near = 0;
        if (__builtin_expect(ri < n_cyc_resets, 0))
            near = m.cycles.retire + 600 >= cyc_resets[ri];
        if (__builtin_expect(near, 0)) {
            snap = m;
            if (m.io_ram)
                memcpy(snap_io, m.io_ram, IO_SIZE);
        }
        int rc = machine_step(&m, &r);
        if (__builtin_expect(near, 0) && rc == 0 && m.cycles.retire > cyc_resets[ri]) {
            uint32_t at = cyc_resets[ri++];
            if (m.cycles.retire > at + 1) {
                m = snap;
                if (m.io_ram)
                    memcpy(m.io_ram, snap_io, IO_SIZE);
            }
            if (trace)
                fprintf(trace, "%u reset\n", at);
            machine_reset(&m);
            memset(m.sdram, fill, SDRAM_SIZE);
            if (sdram_path)
                load_image(m.sdram, SDRAM_SIZE, "SDRAM", sdram_path);
            cycles_reset(&m.cycles, at);
            /* An edge that rose before the reset ended was cleared with the pending bits;
               a later one still becomes pending (the synchronizers aren't reset). */
            while (m.irq_i < m.irq_n && m.irq_at[m.irq_i] < at)
                m.irq_i++;
            m.halted = 0;
            continue;
        }
        if (rc == 0) {
            if (profile_path) {
                profile_add(r.pc, m.cycles_on ? m.cycles.retire - prof_last : 0);
                prof_last = m.cycles.retire;
            }
            if (trace) {
                if (m.cycles_on)
                    fprintf(trace, "%u ", m.cycles.retire);
                fprintf(trace, "%08x %08x", r.pc, r.word);
                if (r.interrupt >= 0)
                    fprintf(trace, " irq %d", r.interrupt);
                if (r.dreg >= 0)
                    fprintf(trace, " r%d=%08x", r.dreg, r.dval);
                if (r.wenable >= 0)
                    fprintf(trace, " write %08x=%08x/%x", r.waddr, r.wdata,
                            (unsigned)r.wenable);
                if (r.pushpop == 1)
                    fprintf(trace, " push %08x", r.push);
                else if (r.pushpop == 2)
                    fprintf(trace, " pop %08x", r.pop);
                if (r.redirect != NO_REDIRECT)
                    fprintf(trace, " -> %08x", r.redirect);
                fputc('\n', trace);
            }
            steps++;
            if (boot_rom_ends && m.pc == ROM_BASE) /* the program returned to the boot ROM */
                m.halted = 1;
            if (m.halted)
                break;
            if (m.devices) {
                /* The devices tick once after every step that didn't stop the run,
                   and an interrupt whose level rose becomes pending. */
                devices_tick(m.devices);
                uint8_t levels = devices_levels(m.devices);
                m.pending |= (uint8_t)(levels & ~io_levels);
                io_levels = levels;
            }
        }
        else {
            error = m.error;
            break;
        }
    }
    if (!error && !m.halted) {
        static char msg[160];
        snprintf(msg, sizeof msg, "no HALT within %ld steps", max_steps);
        error = msg;
    }
    if (trace)
        fclose(trace);
    if (profile_path)
        profile_write(profile_path);
    if (uart_out_path && m.devices) {
        /* Every byte the program sent to the UART, even on an error or max steps. */
        size_t len;
        const uint8_t *out = devices_uart_output(m.devices, &len);
        FILE *f = fopen(uart_out_path, "wb");
        if (!f) {
            fprintf(stderr, "b32emu: cannot open %s: %s\n", uart_out_path,
                    strerror(errno));
            return 1;
        }
        if (len && fwrite(out, 1, len, f) != len) {
            fprintf(stderr, "b32emu: cannot write %s\n", uart_out_path);
            fclose(f);
            return 1;
        }
        fclose(f);
    }
    for (i = 0; i < n_uarts; i++)
        free((void *)pending_uarts[i].data);
    if (m.devices)
        devices_free(m.devices);
    free(m.io_ram);
    free(reset_at);
    free(edge_at);
    free(uart_at);

    for (i = 0; i < 16; i += 4) {
        for (int j = i; j < i + 4; j++) {
            if (j > i)
                fputs("  ", stdout);
            printf("r%-2d %08x", j, m.r[j]);
        }
        fputc('\n', stdout);
    }
    printf("pc  %08x  sp  %02x  err %03x\n", m.pc, m.sp, err_status(&m));
    printf("%ld instructions retired\n", steps);
    if (m.cycles_on && m.halted)
        printf("halted after %u cycles\n", m.cycles.retire + 1);
    if (error) {
        fprintf(stderr, "error: %s\n", error);
        return 1;
    }
    return 0;
}
