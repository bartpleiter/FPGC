#include "devices.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die_oom(void)
{
    fputs("b32emu: out of memory\n", stderr);
    exit(1);
}

/* The UART's buffers grow once, not per step. */
static uint8_t *grow(uint8_t *p, size_t *cap, size_t need)
{
    if (need <= *cap)
        return p;
    size_t n = *cap ? *cap : 64;
    uint8_t *q;
    while (n < need)
        n *= 2;
    q = realloc(p, n);
    if (!q)
        die_oom();
    *cap = n;
    return q;
}

void devices_init(Devices *d)
{
    memset(d, 0, sizeof *d);
}

/* The reset input: the UART's incoming and output bytes stay (the PC's side). */
void devices_reset(Devices *d)
{
    d->cc_count = d->cc_snapshot = 0;
    d->t_count = d->t_reload = d->t_control = 0;
    d->t_expired = 0;
    d->b_led = 0;
    d->u_enabled = 0;
}

void devices_free(Devices *d)
{
    free(d->u_in);
    free(d->u_out);
    d->u_in = d->u_out = NULL;
}

void devices_tick(Devices *d)
{
    d->cc_count++; /* wraps at 2^64 */
    if (d->t_count == 1) {
        d->t_expired = 1;
        d->t_count = (d->t_control & 1) ? d->t_reload : 0; /* periodic: reload */
    }
    else if (d->t_count)
        d->t_count--;
}

/* b32sim's interrupt levels: the timer's flag while its interrupt is enabled (1),
   and a byte waiting at the UART while its interrupt is enabled (2). */
uint8_t devices_levels(const Devices *d)
{
    return (d->t_expired && (d->t_control & 2) ? 1 : 0) |
           (d->u_enabled && d->u_in_len > d->u_in_head ? 2 : 0);
}

/* The registers of the four devices, by byte offset in their 256-byte slot, as
   b32sim's models have them. */
int devices_read(Devices *d, uint32_t offset, uint32_t *out)
{
    uint32_t reg = offset % DEVICE_SLOT;
    switch (offset / DEVICE_SLOT) {
    case 0: /* the UART */
        switch (reg) {
        case 0x00: *out = 0; break;                    /* TRANSMIT */
        case 0x04:                                     /* RECEIVE: pop one byte */
            if (d->u_in_len > d->u_in_head) {
                *out = d->u_in[d->u_in_head++];
            }
            else {
                *out = 0;
            }
            break;
        case 0x08: *out = d->u_in_len > d->u_in_head ? 1 : 0; break; /* STATUS: WAITING */
        case 0x0C: *out = (uint32_t)d->u_enabled; break;           /* CONTROL */
        default: return -1;
        }
        return 0;
    case 1: /* the cycle counter */
        switch (reg) {
        case 0x00: *out = 0; break;                  /* SNAPSHOT reads 0 */
        case 0x04: *out = (uint32_t)d->cc_snapshot; break;      /* LOW */
        case 0x08: *out = (uint32_t)(d->cc_snapshot >> 32); break; /* HIGH */
        default: return -1;
        }
        return 0;
    case 2: /* the timer */
        switch (reg) {
        case 0x00: *out = d->t_count; break;
        case 0x04: *out = d->t_control; break;
        case 0x08: *out = (uint32_t)d->t_expired; break;
        default: return -1;
        }
        return 0;
    case 3: /* the board */
        if (reg == 0x00) {
            *out = d->b_led;
            return 0;
        }
        if (reg == 0x04) { /* the switches: 0 when on, all four off is 0b1111 */
            *out = 0xF;
            return 0;
        }
        return -1;
    default:
        return -1; /* nothing at devices 4 and up */
    }
}

int devices_write(Devices *d, uint32_t offset, uint32_t value)
{
    uint32_t reg = offset % DEVICE_SLOT;
    switch (offset / DEVICE_SLOT) {
    case 0: /* the UART */
        switch (reg) {
        case 0x00: /* TRANSMIT */
            d->u_out = grow(d->u_out, &d->u_out_cap, d->u_out_len + 1);
            d->u_out[d->u_out_len++] = (uint8_t)value;
            break;
        case 0x0C: d->u_enabled = (int)(value & 1); break; /* CONTROL */
        case 0x04: case 0x08: break; /* writes to RECEIVE and STATUS: ignored */
        default: return -1;
        }
        return 0;
    case 1: /* the cycle counter */
        if (reg == 0x00) { /* SNAPSHOT: copies the count */
            d->cc_snapshot = d->cc_count;
            return 0;
        }
        if (reg == 0x04 || reg == 0x08)
            return 0; /* writes to LOW and HIGH: ignored */
        return -1;
    case 2: /* the timer */
        if (reg == 0x00) { /* COUNT: sets the count and its reload */
            d->t_count = d->t_reload = value;
            return 0;
        }
        if (reg == 0x04) { /* CONTROL: its two bits */
            d->t_control = value & 3;
            return 0;
        }
        if (reg == 0x08) { /* STATUS: a write clears the flag */
            d->t_expired = 0;
            return 0;
        }
        return -1;
    case 3: /* the board */
        if (reg == 0x00) { /* LED: bit 0 */
            d->b_led = (uint8_t)(value & 1);
            return 0;
        }
        if (reg == 0x04)
            return 0; /* a write to the switches: ignored */
        return -1;
    default:
        return -1;
    }
}

void devices_uart_input(Devices *d, const uint8_t *data, size_t n)
{
    d->u_in = grow(d->u_in, &d->u_in_cap, d->u_in_len + n);
    memcpy(d->u_in + d->u_in_len, data, n);
    d->u_in_len += n;
}

const uint8_t *devices_uart_output(const Devices *d, size_t *len)
{
    *len = d->u_out_len;
    return d->u_out;
}
