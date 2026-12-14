/* One step of the B32P4: the whole instruction set, interrupts and the reset input. */
#include "cpu.h"

#include <stdio.h>
#include <string.h>

static const char *opcode_name(uint32_t opcode)
{
    static const char *names[] = {
        "ARITH", "ARITHC", "ARITHM", "ARITHMC", "RETI", "SAVPC", "BRANCH",
        "CCACHE", "JUMPR", "JUMP", "POP", "PUSH", "INTID", "WRITE", "READ",
        "HALT"
    };
    return names[opcode];
}

/* The unused bits of the instruction word (the 28 low bits), by opcode. */
static const uint32_t unused_mask[16] = {
    0x000FF000u, /* ARITH */
    0x00000000u, /* ARITHC */
    0x000FF000u, /* ARITHM */
    0x00000000u, /* ARITHMC */
    0x0FFFFFFFu, /* RETI */
    0x00000FF0u, /* SAVPC */
    0x00000000u, /* BRANCH */
    0x0FFFFFFEu, /* CCACHE */
    0x00000F0Eu, /* JUMPR */
    0x00000000u, /* JUMP */
    0x0FFFFFF0u, /* POP */
    0x0FFF000Fu, /* PUSH */
    0x0FFFFFF0u, /* INTID */
    0x00000000u, /* WRITE */
    0x00000000u, /* READ */
    0x0FFFFFFFu, /* HALT (all ones) */
};

/* The reset input (rule 2.25): the registers keep their values but count as unwritten,
   and the stack and the error register are kept. SDRAM is cleared by the caller. */
void machine_reset(Machine *m)
{
    m->written = 1;
    m->pc = ROM_BASE;
    m->sp = 0;
    m->pc_backup = 0;
    m->halted = 0;
    m->int_enable = 0;
    m->enabled_before_write = 0;
    m->int_id = 0;
    m->pending = 0;
    m->n_events = 0;
    m->error[0] = '\0';
}

void machine_init(Machine *m, int strict)
{
    memset(m, 0, sizeof *m);
    cycles_init(&m->cycles);
    m->strict = strict;
    machine_reset(m);
}

void request_interrupt(Machine *m, int number)
{
    m->pending |= (uint8_t)(1 << (number - 1));
}

uint32_t err_status(const Machine *m)
{
    return m->err_flags | ((uint32_t)m->err_first << 8);
}

static uint32_t load_word(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/* The region of an address, as the RTL's cpu_memory_map, for the cycle model. */
static int region_of(uint32_t a)
{
    if (a < SDRAM_SIZE)
        return REGION_SDRAM;
    if ((a >> 12) == 0x04000u)
        return REGION_ROM;
    if ((a >> 26) == 1u || ((a >> 15) == 0x1FFFFu && ((a >> 8) & 0x7Fu) != 0x7Fu))
        return REGION_BUS;
    if ((a >> 15) == 0x1FFFFu && ((a >> 8) & 0x7Fu) == 0x7Fu && (a & 0xFFu) < CPU_IO_SIZE)
        return REGION_CPU_IO;
    return REGION_UNMAPPED;
}

/* The 4-bit size code in binary, as b32sim prints it. */
static void size_binary(char *out, uint32_t code)
{
    for (int i = 3; i >= 0; i--)
        out[3 - i] = (code >> i) & 1 ? '1' : '0';
    out[4] = '\0';
}

static int is_code(uint32_t address)
{
    return address < SDRAM_SIZE || (address >= ROM_BASE && address < ROM_BASE + ROM_SIZE);
}

/* An illegal event of the current step (kinds 1 to 6, as b32sim's ErrorKind).
   Aggregated into the error register at the end of the step. */
static void record_event(Machine *m, int kind)
{
    if (m->n_events < (int)(sizeof m->events / sizeof m->events[0]))
        m->events[m->n_events++] = kind;
}

/* As b32sim's _step aggregates its events: OR the flags, the lowest kind first. */
static inline __attribute__((always_inline)) void aggregate_events(Machine *m, uint32_t pc)
{
    if (!m->n_events)
        return;
    uint32_t flags = 0;
    int first = m->events[0];
    for (int i = 0; i < m->n_events; i++) {
        flags |= 1u << (m->events[i] - 1);
        if (m->events[i] < first)
            first = m->events[i];
    }
    m->err_flags |= flags;
    if (!m->err_first) {
        m->err_first = (uint8_t)first;
        m->err_pc = pc;
    }
}

/* Read a register. Strict mode stops when it wasn't written since reset.
   Returns 0 when the machine stopped (m->error set). */
static uint32_t read_reg(Machine *m, int n, uint32_t pc)
{
    if ((m->written >> n) & 1)
        return m->r[n];
    if (m->strict) {
        snprintf(m->error, sizeof m->error,
                 "IllegalError: pc %08x: r%d is read before it's written", pc, n);
        return 0;
    }
    return m->r[n];
}

/* Write register d (r0 is ignored). */
static void write_reg(Machine *m, Retired *out, int d, uint32_t value)
{
    if (d == 0)
        return;
    m->r[d] = value;
    m->written |= 1u << d;
    out->dreg = d;
    out->dval = value;
}

/* A bad-address event (kind 3). Returns 0 when the machine stopped (strict mode). */
static int bad_address(Machine *m, uint32_t pc, const char *what, uint32_t address)
{
    if (m->strict) {
        snprintf(m->error, sizeof m->error, "IllegalError: pc %08x: %s %08x", pc, what,
                 address);
        return 0;
    }
    record_event(m, 3);
    return 1;
}

/* READ (opcode 14): D = memory[A + sext(c16)], 1, 2 or 4 bytes wide. */
/* --uninit: a read of SDRAM bytes that no store and no image wrote is reported on
   stderr (the first uninit_left of them); the bytes then count as written. */
static void uninit_check(Machine *m, uint32_t address, int size, uint32_t pc)
{
    int k, unset = 0;
    for (k = 0; k < size; k++)
        if (!(m->sdram_set[(address + k) >> 3] & (1u << ((address + k) & 7))))
            unset = 1;
    if (!unset || m->uninit_left <= 0)
        return;
    m->uninit_left--;
    fprintf(stderr, "b32emu: uninit: pc %08x: %d-byte read at %08x of memory never written\n",
            pc, size, address);
    for (k = 0; k < size; k++)
        m->sdram_set[(address + k) >> 3] |= (uint8_t)(1u << ((address + k) & 7));
}

static int memory_read(Machine *m, Retired *out, uint32_t word, uint32_t pc)
{
    uint32_t size_code = (word >> 4) & 0xF;
    uint32_t c16 = (word >> 12) & 0xFFFF;
    uint32_t address, w = 0, value;
    int d = (int)(word & 0xF);
    int size, signed_x;

    switch (size_code) {
    case 0:  size = 4; signed_x = 0; break;
    case 1:  size = 1; signed_x = 1; break;
    case 2:  size = 2; signed_x = 1; break;
    case 5:  size = 1; signed_x = 0; break;
    case 6:  size = 2; signed_x = 0; break;
    default:
        if (m->strict) {
            char sb[5];
            size_binary(sb, size_code);
            snprintf(m->error, sizeof m->error,
                     "IllegalError: pc %08x: reserved read size %s", pc, sb);
            return 0;
        }
        record_event(m, 1);
        return 1; /* no register written */
    }
    address = read_reg(m, (int)((word >> 8) & 0xF), pc) + (uint32_t)(int32_t)(int16_t)c16;
    if (m->error[0])
        return 0;
    out->rregion = region_of(address); /* as the RTL, on the address before aligning */
    out->raddr = address;
    if (address % (uint32_t)size) {
        if (m->strict) {
            snprintf(m->error, sizeof m->error,
                     "IllegalError: pc %08x: %d-byte access at %08x", pc, size, address);
            return 0;
        }
        record_event(m, 2);
        address &= ~(size - 1);
    }
    if (address >= CPU_IO_BASE && address < CPU_IO_BASE + CPU_IO_SIZE) {
        /* The CPU-internal I/O registers: only word reads, to the five registers. */
        if (size != 4) {
            if (!bad_address(m, pc, "read from CPU I/O ", address))
                return 0;
            w = 0;
        }
        else
            switch (address - CPU_IO_BASE) {
            case 0x0: w = m->pc_backup; break;
            case 0x4: w = m->sp; break;
            case 0x8: w = err_status(m); break;
            case 0xC: w = m->err_pc; break;
            default:  w = m->int_enable; break; /* 0x10 */
            }
    }
    else if (address < SDRAM_SIZE) {
        if (m->sdram_set)
            uninit_check(m, address, size, pc);
        w = load_word(m->sdram + (address & ~3u));
    }
    else if (address >= ROM_BASE && address < ROM_BASE + ROM_SIZE)
        w = load_word(m->rom + ((address - ROM_BASE) & ~3u));
    else if (address >= IO_BASE && address < IO_BASE + IO_SIZE) {
        /* The device region: with --io-ram it is RAM that starts at 0, as the bus
           model has it; with the devices, the bridge takes only word reads of a
           register that the device has, and anything else is a bad address that
           reads 0. */
        if (m->io_ram)
            w = load_word(m->io_ram + ((address - IO_BASE) & ~3u));
        else if (m->devices) {
            if (size != 4 || devices_read(m->devices, address - IO_BASE, &w) != 0) {
                if (!bad_address(m, pc, "read from device ", address))
                    return 0;
                w = 0;
            }
        }
        else
            w = 0; /* nothing attached */
    }
    else if (!bad_address(m, pc, "read from unmapped ", address))
        return 0;
    else
        w = 0; /* b32sim reads 0 from the bad address */

    value = (w >> ((address & 3) * 8)) & (size == 4 ? 0xFFFFFFFFu : ((1u << (8 * size)) - 1));
    if (signed_x && size < 4 && (value & (1u << (8 * size - 1))))
        value |= ~((1u << (8 * size)) - 1);
    write_reg(m, out, d, value);
    return 1;
}

/* A byte or half of the CPU-internal I/O registers, as a full word. */
static void cpu_io_write(Machine *m, uint32_t offset, uint32_t data)
{
    switch (offset) {
    case 0x0: m->pc_backup = data; break;
    case 0x4: m->sp = (uint8_t)data; break;
    case 0x8: m->err_flags = m->err_first = 0; m->err_pc = 0; break;
    default:  /* 0x10: the jump right after this write may still use the old value */
        m->enabled_before_write = m->int_enable;
        m->int_enable = data & 1;
        break;
    }
}

/* WRITE (opcode 13): memory[A + sext(c16)] = B, 1, 2 or 4 bytes wide.
   Returns 0 when the machine stopped. */
static int memory_write(Machine *m, Retired *out, uint32_t word, uint32_t pc)
{
    uint32_t size_code = word & 0xF;
    uint32_t c16 = (word >> 12) & 0xFFFF;
    uint32_t address, value, shift, data, mask;
    int a = (int)((word >> 8) & 0xF);
    int b = (int)((word >> 4) & 0xF);
    int size;

    switch (size_code) {
    case 0:  size = 4; break;
    case 1:  size = 1; break;
    case 2:  size = 2; break;
    default:
        if (m->strict) {
            char sb[5];
            size_binary(sb, size_code);
            snprintf(m->error, sizeof m->error,
                     "IllegalError: pc %08x: reserved write size %s", pc, sb);
            return 0;
        }
        record_event(m, 1);
        return 1; /* no write */
    }
    address = read_reg(m, a, pc) + (uint32_t)(int32_t)(int16_t)c16;
    if (m->error[0])
        return 0;
    out->wregion = region_of(address); /* as the RTL, on the address before aligning */
    if (address % (uint32_t)size) {
        if (m->strict) {
            snprintf(m->error, sizeof m->error,
                     "IllegalError: pc %08x: %d-byte access at %08x", pc, size, address);
            return 0;
        }
        record_event(m, 2);
        address &= ~(size - 1);
    }
    value = read_reg(m, b, pc);
    if (m->error[0])
        return 0;
    shift = (address & 3) * 8;
    mask = (size == 4 ? 0xFFFFFFFFu : (1u << (8 * size)) - 1) << shift;
    data = (value << shift) & mask;
    out->waddr = address & ~3u;
    out->wdata = data;
    out->wenable = (int)(((1u << size) - 1) << (address & 3));

    if (address >= CPU_IO_BASE && address < CPU_IO_BASE + CPU_IO_SIZE) {
        /* Only whole-word writes to the four writable registers. */
        if (mask != 0xFFFFFFFFu || address - CPU_IO_BASE == 0xC) {
            if (!bad_address(m, pc, "write to CPU I/O ", address & ~3u))
                return 0;
        }
        else
            cpu_io_write(m, address - CPU_IO_BASE, data);
    }
    else if (address < SDRAM_SIZE) {
        uint32_t wa = address & ~3u, w = load_word(m->sdram + wa);
        w = (w & ~mask) | (data & mask);
        memcpy(m->sdram + wa, &w, 4);
        if (m->sdram_set)
            for (int k = 0; k < 4; k++)
                if (mask & (0xFFu << (8 * k)))
                    m->sdram_set[(wa + k) >> 3] |= (uint8_t)(1u << ((wa + k) & 7));
    }
    else if (address >= ROM_BASE && address < ROM_BASE + ROM_SIZE) {
        if (!bad_address(m, pc, "write to rom at ", address))
            return 0;
    }
    else if (address >= IO_BASE && address < IO_BASE + IO_SIZE) {
        /* The device region: with --io-ram it is RAM that starts at 0; with the
           devices, the bridge takes only word writes of a register that the device
           has, and anything else is a bad address that changes nothing. */
        if (m->io_ram) {
            uint32_t wa = (address - IO_BASE) & ~3u, w = load_word(m->io_ram + wa);
            w = (w & ~mask) | (data & mask);
            memcpy(m->io_ram + wa, &w, 4);
        }
        else if (m->devices &&
                 (mask != 0xFFFFFFFFu ||
                  devices_write(m->devices, address - IO_BASE, data) != 0)) {
            if (!bad_address(m, pc, "write to device ", address & ~3u))
                return 0;
        }
        /* nothing attached: dropped, but in the trace */
    }
    else if (!bad_address(m, pc, "write to unmapped ", address))
        return 0;
    return 1;
}

/* ARITH (opcode 0) and ARITHC (opcode 1). Returns 0 when the machine stopped.
   Inlined: it is the hot path, and the call would cost a prologue and a return. */
static inline __attribute__((always_inline)) int alu(Machine *m, Retired *out,
                                                     uint32_t word,
                                              int is_const, uint32_t pc)
{
    uint32_t op = (word >> 24) & 0xF;
    uint32_t a, b, res;
    int d = (int)(word & 0xF);
    /* ARITH: a is [11:8], b is [7:4]. ARITHC: a is [7:4], the constant is [23:8]. */
    int a_reg = (int)((word >> (is_const ? 4 : 8)) & 0xF);
    int b_reg = (int)((word >> 4) & 0xF);
    int illegal = 0;

    if ((op > 7 && op < 10) || op == 15) { /* 1000, 1001, 1111 are reserved */
        if (m->strict) {
            char ob[5];
            size_binary(ob, op);
            snprintf(m->error, sizeof m->error,
                     "IllegalError: pc %08x: reserved operation %s", pc, ob);
            return 0;
        }
        illegal = 1; /* hardware: remember the event, no register written */
    }

    if (illegal) {
        record_event(m, 1); /* ILLEGAL_INSTRUCTION is kind 1 */
        return 1;
    }

    /* load doesn't use A, and not doesn't use B. */
    a = (is_const && op == 12) ? 0 : read_reg(m, a_reg, pc);
    if (m->error[0])
        return 0;
    if (!is_const && op == 7)
        b = 0;
    else if (!is_const)
        b = read_reg(m, b_reg, pc);
    else if (op == 12 || op == 13)
        b = (word >> 8) & 0xFFFF;
    else
        b = (int32_t)(int16_t)((word >> 8) & 0xFFFF) & 0xFFFFFFFFu;
    if (m->error[0])
        return 0;

    switch (op) {
    case 0:  res = a | b; break;
    case 1:  res = a & b; break;
    case 2:  res = a ^ b; break;
    case 3:  res = a + b; break;
    case 4:  res = a - b; break;
    case 5:  res = a << (b & 31); break;
    case 6:  res = a >> (b & 31); break;
    case 7:  res = ~a; break;
    case 10: res = (uint32_t)((int32_t)a < (int32_t)b); break;
    case 11: res = a < b; break;
    case 12: res = b; break;
    case 13: res = ((b & 0xFFFF) << 16) | (a & 0xFFFF); break;
    case 14: res = (uint32_t)((int32_t)a >> (b & 31)); break;
    default: res = 0; break; /* unreachable */
    }
    write_reg(m, out, d, res);
    return 1;
}

/* ARITHM (opcode 2) and ARITHMC (opcode 3): the multiply and divide operations.
   The 64-bit intermediates keep INT32_MIN / -1 and friends defined.
   Returns 0 when the machine stopped. Inlined as alu: called on every muldiv. */
static inline __attribute__((always_inline)) int muldiv(Machine *m, Retired *out,
                                                        uint32_t word,
                                                 int is_const, uint32_t pc)
{
    uint32_t op = (word >> 24) & 0xF;
    uint32_t a, b, res;
    int d = (int)(word & 0xF);
    int a_reg = (int)((word >> (is_const ? 4 : 8)) & 0xF);
    int b_reg = (int)((word >> 4) & 0xF);

    if (op >= 8 && op < 14) { /* 1000 to 1101 are reserved */
        if (m->strict) {
            char ob[5];
            size_binary(ob, op);
            snprintf(m->error, sizeof m->error,
                     "IllegalError: pc %08x: reserved operation %s", pc, ob);
            return 0;
        }
        record_event(m, 1);
        return 1; /* no register written */
    }

    a = read_reg(m, a_reg, pc);
    if (m->error[0])
        return 0;
    if (is_const)
        b = (uint32_t)(int32_t)(int16_t)((word >> 8) & 0xFFFF);
    else {
        b = read_reg(m, b_reg, pc);
        if (m->error[0])
            return 0;
    }

    switch (op) {
    case 0: /* mults */
        res = (uint32_t)((int64_t)(int32_t)a * (int64_t)(int32_t)b);
        break;
    case 1: /* multu */
        res = (uint32_t)((uint64_t)a * b);
        break;
    case 2: /* multfp */
        res = (uint32_t)(((int64_t)(int32_t)a * (int64_t)(int32_t)b) >> 16);
        break;
    case 3: /* divs */
        res = b ? (uint32_t)(((int64_t)(int32_t)a) / ((int64_t)(int32_t)b))
                : 0xFFFFFFFFu;
        break;
    case 4: /* divu */
        res = b ? (uint32_t)((uint64_t)a / b) : 0xFFFFFFFFu;
        break;
    case 5: /* divfp */
        res = b ? (uint32_t)((((int64_t)(int32_t)a) << 16) / ((int64_t)(int32_t)b))
                : 0xFFFFFFFFu;
        break;
    case 6: { /* mods */
        int64_t n = (int64_t)(int32_t)a, dv = (int64_t)(int32_t)b;
        res = b ? (uint32_t)(n - dv * (n / dv)) : a;
        break;
    }
    case 7: /* modu */
        res = b ? (uint32_t)((uint64_t)a % b) : a;
        break;
    case 14: /* mulshi */
        res = (uint32_t)(((int64_t)(int32_t)a * (int64_t)(int32_t)b) >> 32);
        break;
    default: /* 15: multuhi */
        res = (uint32_t)(((uint64_t)a * b) >> 32);
        break;
    }
    write_reg(m, out, d, res);
    return 1;
}

/* As b32sim's branch_taken: the six conditions, signed when s. */
static int branch_taken(uint32_t cond, uint32_t s, uint32_t a, uint32_t b)
{
    int32_t sa = (int32_t)a, sb = (int32_t)b;
    switch (cond) {
    case 0:  return a == b;
    case 1:  return s ? sa > sb : a > b;
    case 2:  return s ? sa >= sb : a >= b;
    case 4:  return a != b;
    case 5:  return s ? sa < sb : a < b;
    case 6:  return s ? sa <= sb : a <= b;
    default: return 0; /* unreachable: cond 3 and 7 are rejected before this */
    }
}

/* b32sim's _interrupt_point: the instruction right after a write to INT_ENABLE may
   still use the old value. */
static int interrupt_point(Machine *m);
static void irq_deliver(Machine *m, uint32_t c);

/* With --cycles, before the step's work: the word after it (IF fetches it next), the
   cycle model up to EX, and the interrupts pending by then (cpu_interrupts: two
   synchronizers, the edge, the pending bit: 4 cycles after the input rises). Out of
   line, so the step without --cycles stays as fast as it was. */
static __attribute__((noinline)) void cycles_pre(Machine *m, uint32_t word, uint32_t pc,
                                                 int has_target, Retired *out)
{
    uint32_t e;

    m->enable_at_start = m->int_enable;
    if (is_code(pc + 4))
        out->next_word = pc + 4 < ROM_BASE ? load_word(m->sdram + pc + 4)
                                           : load_word(m->rom + (pc + 4 - ROM_BASE));
    e = cycles_begin(&m->cycles, word, pc, out->next_word);
    m->cur_e = e;
    irq_deliver(m, e);
    if (has_target && interrupt_point(m))
        irq_deliver(m, e + 1); /* the number is the lowest pending in MEM */
}

/* With --cycles: a step that changed INT_ENABLE makes it visible when it retires. */
static void enable_changed(Machine *m, int en0)
{
    if (m->int_enable != en0) {
        m->enable_old = en0;
        m->enable_since = m->cycles.retire;
    }
}

/* With --cycles: the interrupts whose pending bit is set by cycle c. */
static void irq_deliver(Machine *m, uint32_t c)
{
    while (m->irq_i < m->irq_n && m->irq_at[m->irq_i] + 4 <= c)
        m->pending |= m->irq_bits[m->irq_i++];
}

static int interrupt_point(Machine *m)
{
    if (__builtin_expect(m->cycles_on, 0)) /* EX decides with the INT_ENABLE committed then */
        return m->pending && (m->cur_e >= m->enable_since ? m->int_enable : m->enable_old);
    return m->pending && (m->int_enable || m->enabled_before_write);
}

/* b32sim's _take_interrupt: the lowest pending number, at the interrupt vector. */
static void take_interrupt(Machine *m, uint32_t pc, Retired *out)
{
    int number = __builtin_ctz(m->pending) + 1; /* lowest number first */
    m->pending &= (uint8_t)~(1 << (number - 1));
    m->pc_backup = pc;
    m->int_enable = 0;
    m->int_id = number;
    m->pc = INTERRUPT_VECTOR;
    out->interrupt = number;
    out->redirect = INTERRUPT_VECTOR;
}

/* b32sim's _redirect_target: the target of a jump, a taken branch or a halt,
   before the instruction retires. Returns 0 when the machine stopped. */
static int redirect_target(Machine *m, uint32_t word, uint32_t opcode, uint32_t pc,
                           uint32_t *target, int *has_target)
{
    *has_target = 0;
    if (opcode == 9) { /* JUMP: c27 is [27:1], o is [0] */
        uint32_t c27 = (word >> 1) & 0x7FFFFFFu;
        int64_t offset =
            (c27 & 0x4000000u) ? (int32_t)(c27 - 0x8000000u) : (int32_t)c27;
        *target = (word & 1) ? (uint32_t)(pc + offset) : c27;
        *has_target = 1;
    }
    else if (opcode == 8) { /* JUMPR: B + sext(c16), plus pc when o */
        uint32_t v = read_reg(m, (int)((word >> 4) & 0xF), pc);
        if (m->error[0])
            return 0;
        *target = v + (uint32_t)(int32_t)(int16_t)((word >> 12) & 0xFFFF);
        if (word & 1)
            *target += pc;
        *has_target = 1;
    }
    else if (opcode == 6) { /* BRANCH: cond is [3:1], s is [0]; s is ignored for eq/ne */
        uint32_t cond = (word >> 1) & 7, va, vb;
        if (cond != 3 && cond != 7) { /* 0011 and 0111 are reserved */
            va = read_reg(m, (int)((word >> 8) & 0xF), pc);
            if (m->error[0])
                return 0;
            vb = read_reg(m, (int)((word >> 4) & 0xF), pc);
            if (m->error[0])
                return 0;
            if (branch_taken(cond, word & 1, va, vb)) {
                *target = pc + (uint32_t)(int32_t)(int16_t)((word >> 12) & 0xFFFF);
                *has_target = 1;
            }
        }
    }
    else if (opcode == 15) { /* HALT */
        *target = pc;
        *has_target = 1;
    }
    return 1;
}

/* b32sim's _jump_target: the target must be a multiple of 4 in SDRAM or ROM
   (bad jump target, kind 4), and execution goes to it rounded down anyway. */
static int jump_target(Machine *m, uint32_t target, uint32_t pc, uint32_t *dst)
{
    if (target % 4 || !is_code(target)) {
        if (m->strict) {
            snprintf(m->error, sizeof m->error, "IllegalError: pc %08x: jump target %08x",
                     pc, target);
            return 0;
        }
        record_event(m, 4);
    }
    *dst = target & ~3u;
    return 1;
}

/* Strict mode: the unused bits of this opcode must be 0. The mask is passed per
   case, so the hot loop has no mask table lookup. Returns 0 when the machine stopped
   (m->error set). */
static inline __attribute__((always_inline)) int
unused_bits(Machine *m, uint32_t word, uint32_t mask, uint32_t opcode, uint32_t pc)
{
    if ((word & mask) && m->strict) {
        snprintf(m->error, sizeof m->error, "IllegalError: pc %08x: %s: unused bits not 0",
                 pc, opcode_name(opcode));
        return 0;
    }
    return 1;
}

/* The plain loop: no trace, no --cycles, no devices and no scheduled
   resets, edges or UART bytes, so no interrupt can ever become pending. The step's
   work is the whole loop, with one merged dispatch: a branch, a jump, RETI or HALT
   sets the pc directly, without the redirect_target round trip. The state that
   changes every step (the pc, the stack pointer, the halted flag, the events) is
   kept in locals and flushed only when the loop ends or the machine stops. Returns
   the instructions retired; m->error or m->halted say how it stopped. */
long machine_run(Machine *m, long max_steps)
{
    static Retired dummy;
    uint8_t *sdram = m->sdram, *rom = m->rom;
    uint32_t *stack = m->stack;
    uint32_t pc = m->pc;
    uint8_t sp = m->sp;
    int halted = m->halted;
    long steps = 0;

    for (;;) {
        uint32_t word, opcode, target = 0;
        int has_target = 0;

        if (steps >= max_steps || halted)
            break;
        if (pc < SDRAM_SIZE)
            word = load_word(sdram + pc);
        else if (pc < ROM_BASE + ROM_SIZE)
            word = load_word(rom + (pc - ROM_BASE));
        else {
            snprintf(m->error, sizeof m->error,
                     "SimError: fetch from %08x, outside SDRAM and ROM", pc);
            goto done;
        }
        opcode = word >> 28;
        uint32_t ip = pc; /* this instruction's pc, for messages and events */
        pc += 4; /* as in b32sim's _step: the pc advances when the step begins */

        switch (opcode) {
        case 0:
            if (!unused_bits(m, word, 0xFF000, opcode, ip))
                goto done;
            if (!alu(m, &dummy, word, 0, ip))
                goto done;
            break;
        case 1:
            if (!alu(m, &dummy, word, 1, ip))
                goto done;
            break;
        case 2:
            if (!unused_bits(m, word, 0xFF000, opcode, ip))
                goto done;
            if (!muldiv(m, &dummy, word, 0, ip))
                goto done;
            break;
        case 3:
            if (!muldiv(m, &dummy, word, 1, ip))
                goto done;
            break;
        case 4: /* RETI: re-enable interrupts and jump to PC_BACKUP */
            if (!unused_bits(m, word, 0x0FFFFFFF, opcode, ip))
                goto done;
            m->int_enable = 1;
            target = m->pc_backup;
            has_target = 1;
            break;
        case 5: /* SAVPC: D = ip + sext(c16) */
            if (!unused_bits(m, word, 0xFF0, opcode, ip))
                goto done;
            write_reg(m, &dummy, (int)(word & 0xF),
                      ip + (uint32_t)(int32_t)(int16_t)((word >> 12) & 0xFFFF));
            break;
        case 6: { /* BRANCH: cond is [3:1], s is [0]; s is ignored for eq/ne */
            uint32_t cond = (word >> 1) & 7;
            if (cond != 3 && cond != 7) {
                uint32_t va, vb;
                va = read_reg(m, (int)((word >> 8) & 0xF), ip);
                if (!m->error[0]) {
                    vb = read_reg(m, (int)((word >> 4) & 0xF), ip);
                    if (!m->error[0] && branch_taken(cond, word & 1, va, vb)) {
                        target = ip + (uint32_t)(int32_t)(int16_t)((word >> 12) & 0xFFFF);
                        has_target = 1;
                    }
                }
            }
            else if (m->strict) { /* the reserved conditions */
                snprintf(m->error, sizeof m->error,
                         "IllegalError: pc %08x: reserved branch condition", ip);
                goto done;
            }
            else
                record_event(m, 1);
            break;
        }
        case 7: /* CCACHE: execution goes to the next instruction, as always */
            if (!unused_bits(m, word, 0x0FFFFFFE, opcode, ip))
                goto done;
            break;
        case 8: { /* JUMPR: B + sext(c16), plus ip when o */
            uint32_t v;
            if (!unused_bits(m, word, 0xF0E, opcode, ip))
                goto done;
            v = read_reg(m, (int)((word >> 4) & 0xF), ip);
            if (m->error[0])
                goto done;
            target = v + (uint32_t)(int32_t)(int16_t)((word >> 12) & 0xFFFF);
            if (word & 1)
                target += ip;
            has_target = 1;
            break;
        }
        case 9: { /* JUMP: c27 is [27:1], o is [0] */
            uint32_t c27 = (word >> 1) & 0x7FFFFFFu;
            int64_t offset = (c27 & 0x4000000u) ? (int32_t)(c27 - 0x8000000u) : (int32_t)c27;
            target = (word & 1) ? (uint32_t)(ip + offset) : c27;
            has_target = 1;
            break;
        }
        case 10: { /* POP: D = stack[--SP], underflow is kind 6 */
            uint32_t v;
            if (!unused_bits(m, word, 0x0FFFFFF0, opcode, ip))
                goto done;
            if (sp == 0) {
                if (m->strict) {
                    snprintf(m->error, sizeof m->error,
                             "IllegalError: pc %08x: pop on an empty stack", ip);
                    goto done;
                }
                record_event(m, 6);
            }
            sp = (uint8_t)((sp - 1) & 0xFF);
            v = stack[sp];
            write_reg(m, &dummy, (int)(word & 0xF), v);
            break;
        }
        case 11: { /* PUSH: stack[SP++] = B, overflow is kind 5 */
            uint32_t v;
            if (!unused_bits(m, word, 0x0FFF000F, opcode, ip))
                goto done;
            if (sp == 255) {
                if (m->strict) {
                    snprintf(m->error, sizeof m->error,
                             "IllegalError: pc %08x: push on a full stack", ip);
                    goto done;
                }
                record_event(m, 5); /* hardware: the push still happens */
            }
            v = read_reg(m, (int)((word >> 4) & 0xF), ip);
            if (m->error[0])
                goto done;
            stack[sp] = v;
            sp = (uint8_t)((sp + 1) & 0xFF);
            break;
        }
        case 12: /* INTID: D = the number of the last interrupt taken */
            if (!unused_bits(m, word, 0x0FFFFFF0, opcode, ip))
                goto done;
            write_reg(m, &dummy, (int)(word & 0xF), (uint32_t)m->int_id);
            break;
        case 13:
            m->sp = sp; /* so that a write to the SP register sees the current sp */
            if (!memory_write(m, &dummy, word, ip))
                goto done;
            sp = m->sp; /* cpu_io_write may have written the stack pointer */
            break;
        case 14:
            m->sp = sp; /* cpu_io_read may read the stack pointer */
            if (!memory_read(m, &dummy, word, ip))
                goto done;
            break;
        case 15: /* HALT: stays at this instruction; the ip is a code address, */
            if ((word & 0x0FFFFFFF) != 0x0FFFFFFF && m->strict) { /* all ones */
                snprintf(m->error, sizeof m->error, "IllegalError: pc %08x: %s: not all ones",
                         ip, opcode_name(opcode));
                pc = ip; /* b32sim reports the faulting pc here, not the advanced one */
                goto done;
            }
            halted = 1; /* a multiple of 4, so the jump check below passes */
            target = ip;
            has_target = 1;
            break;
        }

        if (has_target) {
            if (target % 4 || !is_code(target)) { /* as in b32sim's _jump_target */
                if (m->strict) {
                    snprintf(m->error, sizeof m->error,
                             "IllegalError: pc %08x: jump target %08x", ip, target);
                    goto done;
                }
                record_event(m, 4);
            }
            pc = target & ~3u;
        }
        aggregate_events(m, ip); /* as in b32sim's _step: OR the flags, lowest kind first */
        m->n_events = 0; /* the helpers record into m, as machine_step has it */
        steps++;
    }
done:
    m->pc = pc;
    m->sp = sp;
    m->halted = halted;
    return steps;
}

int machine_step(Machine *m, Retired *out)
{
    uint32_t pc = m->pc, word, opcode, target = 0;
    int has_target = 0;

    if (!is_code(pc)) {
        snprintf(m->error, sizeof m->error,
                 "SimError: fetch from %08x, outside SDRAM and ROM", pc);
        return -1;
    }
    word = pc < ROM_BASE ? load_word(m->sdram + pc) : load_word(m->rom + (pc - ROM_BASE));
    opcode = word >> 28;

    /* Strict mode: the unused bits must be 0 (all ones for HALT). */
    if ((word & unused_mask[opcode]) != (opcode == 15 ? unused_mask[opcode] : 0) &&
        m->strict) {
        snprintf(m->error, sizeof m->error, "IllegalError: pc %08x: %s: %s", pc,
                 opcode_name(opcode),
                 opcode == 15 ? "not all ones" : "unused bits not 0");
        return -1;
    }

    out->pc = pc;
        out->word = word;
    out->next_word = 0;
    out->dreg = -1;
    out->dval = 0;
    out->wenable = -1;
    out->rregion = -1;
    out->wregion = -1;
    out->pushpop = -1;
    out->interrupt = -1;
    out->redirect = NO_REDIRECT;

    m->n_events = 0;
    if (!redirect_target(m, word, opcode, pc, &target, &has_target))
        return -1;

    if (__builtin_expect(m->cycles_on, 0))
        cycles_pre(m, word, pc, has_target, out);
    if (has_target && interrupt_point(m)) {
        take_interrupt(m, pc, out);
        m->enabled_before_write = 0;
        if (m->cycles_on) {
            m->cycles.retire = cycles_end(&m->cycles, word, out);
            enable_changed(m, m->enable_at_start);
        }
        return 0; /* its events are lost, as in b32sim */
    }
    m->enabled_before_write = 0;

    m->pc = pc + 4;
    if (opcode == 0 || opcode == 1) {
        if (!alu(m, out, word, opcode == 1, pc))
            return -1;
    }
    else if (opcode == 2 || opcode == 3) {
        if (!muldiv(m, out, word, opcode == 3, pc))
            return -1;
    }
    else if (opcode == 5) { /* SAVPC: D = pc + sext(c16) */
        write_reg(m, out, (int)(word & 0xF),
                  pc + (uint32_t)(int32_t)(int16_t)((word >> 12) & 0xFFFF));
    }
    else if (opcode == 6) { /* BRANCH: the reserved conditions */
        if (((word >> 1) & 7) == 3 || ((word >> 1) & 7) == 7) {
            if (m->strict) {
                snprintf(m->error, sizeof m->error,
                         "IllegalError: pc %08x: reserved branch condition", pc);
                return -1;
            }
            record_event(m, 1);
        }
    }
    else if (opcode == 10) { /* POP: D = stack[--SP], underflow is kind 6 */
        uint32_t v;
        if (m->sp == 0) {
            if (m->strict) {
                snprintf(m->error, sizeof m->error,
                         "IllegalError: pc %08x: pop on an empty stack", pc);
                return -1;
            }
            record_event(m, 6);
        }
        m->sp = (m->sp - 1) & 0xFF;
        v = m->stack[m->sp];
        out->pop = v;
        out->pushpop = 2;
        write_reg(m, out, (int)(word & 0xF), v);
    }
    else if (opcode == 11) { /* PUSH: stack[SP++] = B, overflow is kind 5 */
        uint32_t v;
        if (m->sp == 255) {
            if (m->strict) {
                snprintf(m->error, sizeof m->error,
                         "IllegalError: pc %08x: push on a full stack", pc);
                return -1;
            }
            record_event(m, 5); /* hardware: the push still happens */
        }
        v = read_reg(m, (int)((word >> 4) & 0xF), pc);
        if (m->error[0])
            return -1;
        out->push = m->stack[m->sp] = v;
        out->pushpop = 1;
        m->sp = (m->sp + 1) & 0xFF;
    }
    else if (opcode == 8 || opcode == 9) {
        /* JUMPR and JUMP: nothing to do here, only the redirect above */
    }
    else if (opcode == 13) {
        if (!memory_write(m, out, word, pc))
            return -1;
    }
    else if (opcode == 14) {
        if (!memory_read(m, out, word, pc))
            return -1;
    }
    else if (opcode == 4) { /* RETI: re-enable interrupts and jump to PC_BACKUP */
        m->int_enable = 1;
        target = m->pc_backup;
        has_target = 1;
    }
    else if (opcode == 7) { /* CCACHE: redirect to the next instruction, not a jump */
        out->redirect = m->pc;
    }
    else if (opcode == 12) { /* INTID: D = the number of the last interrupt taken */
        write_reg(m, out, (int)(word & 0xF), (uint32_t)m->int_id);
    }
    else if (opcode == 15) {
        m->halted = 1;
    }

    if (has_target && !jump_target(m, target, pc, &target))
        return -1;
    if (has_target) {
        out->redirect = target;
        m->pc = target;
    }

    aggregate_events(m, pc);
    if (m->cycles_on) {
        m->cycles.retire = cycles_end(&m->cycles, word, out);
        enable_changed(m, m->enable_at_start);
    }
    return 0;
}
