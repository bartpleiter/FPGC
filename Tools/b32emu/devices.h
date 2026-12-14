/* b32emu's I/O devices, as b32sim's models: the UART, the cycle counter, the timer
   and the board, behind the device bridge from 0xFFFF8000 (device n at offset 256 * n,
   word accesses only). One tick per step. */
#ifndef B32EMU_DEVICES_H
#define B32EMU_DEVICES_H

#include <stddef.h>
#include <stdint.h>

#define DEVICE_SLOT 256 /* bytes per device */

typedef struct {
    uint64_t cc_count, cc_snapshot;  /* the cycle counter, 64 bits */
    uint32_t t_count, t_reload, t_control; /* the timer */
    int t_expired;
    uint8_t b_led;                    /* the board's LED; the switches read 0b1111 */
    uint8_t *u_in; size_t u_in_len; size_t u_in_cap; size_t u_in_head; /* the UART */
    uint8_t *u_out; size_t u_out_len; size_t u_out_cap;
    int u_enabled;
} Devices;

void devices_init(Devices *d);        /* the power-up state */
void devices_reset(Devices *d);       /* the reset input: the UART's bytes stay */
void devices_free(Devices *d);
void devices_tick(Devices *d);        /* one step */
uint8_t devices_levels(const Devices *d); /* bit 0: the timer, bit 1: the UART */

/* Offset from 0xFFFF8000. 0: ok, -1: a BusError (no device, or no such register). */
int devices_read(Devices *d, uint32_t offset, uint32_t *out);
int devices_write(Devices *d, uint32_t offset, uint32_t value);

void devices_uart_input(Devices *d, const uint8_t *data, size_t n);
const uint8_t *devices_uart_output(const Devices *d, size_t *len);

#endif
