/*
 * The MC68705P5 microcontroller (an HMOS 6805): Tokio's MCU.
 *
 * After MAME's src/devices/cpu/m6805 (m6805.cpp, 6805ops.hxx, m6805defs.h:
 * Aaron Giles, Vas Crabb; m68705.cpp: Vas Crabb; license BSD-3-Clause): the
 * instruction set, the HMOS cycle counts, the interrupts (/INT latched,
 * the timer's level), the ports with their data direction registers (port A
 * open drain, port C four bits), the timer/counter and its prescaler, set by
 * the mask option register in the EPROM (0x784) or by the program.
 *
 * Memory, 11 address bits: 0000-000f the registers, 0010-007f RAM, 0080-07ff
 * the EPROM (with the vectors at 07f8-07ff). The bootstrap ROM and the EPROM
 * programming are left out.
 *
 * Cycles are the CPU's own: the clock divided by four (Tokio: 3 MHz, 750,000
 * cycles a second).
 *
 * A loop that changes nothing (a wait on a RAM flag or a port's bit, a
 * branch to itself) passes at once to the end of the run, or to the cycle
 * before the timer's next zero crossing, whichever is first: at its
 * backward branch, the registers as they were a turn before, nothing
 * written and the timer's counter not read meanwhile. The ports change
 * only between runs. A loop that reads no register at all can be left only
 * by an interrupt: the next run passes its whole turns at once from its
 * start.
 */
#ifndef M6805_H
#define M6805_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct m6805
{
    uint8_t a, x, cc, s;
    uint16_t pc, ea;
    int32_t icount;
    uint8_t pending;   /* bit 0 /INT (latched), bit 1 the timer (level) */
    uint8_t irq_state; /* the lines, the same bits */

    const uint8_t *rom; /* the 2 KB EPROM image */
    uint8_t ram[0x80];  /* 0010-007f */

    /* ports A-C */
    uint8_t latch[3], ddr[3], input[3];
    /* the board: a port's input when read (NULL: input[] as set by
     * m6805_port_input), and its output when it changes */
    uint8_t (*port_r)(struct m6805 *cpu, int port);
    void (*port_w)(struct m6805 *cpu, int port, uint8_t data);

    /* the timer/counter (m6805_timer) */
    uint8_t tdr, tcr, prescale, divisor, source, options;

    /* the polling loop detector (see m6805.c) */
    struct
    {
        uint16_t pc;
        uint8_t a, x, cc, s, valid;
        uint8_t confirmed; /* a turn seen to change nothing */
        uint8_t io;        /* and it read a register (a port, the timer's) */
        int32_t icount, period;
    } spin;
    uint8_t wrote, read_tdr, read_io; /* since the last check */

    uint32_t insns, skipped; /* the host harness (BB_Z80_COUNT) */
} m6805_t;

/* Once: the EPROM image (its mask option register sets up the timer). */
void m6805_init(m6805_t *cpu, const uint8_t *rom);
void m6805_reset(m6805_t *cpu);

/* Runs for at least `cycles` cycles; the overshoot is carried over. */
void m6805_run(m6805_t *cpu, int cycles);

/* The /INT line: 1 asserted (low). A request is latched until taken. */
void m6805_set_irq(m6805_t *cpu, int state);

/* A port's input pins, for a port the board drives (port A on Tokio). */
void m6805_port_input(m6805_t *cpu, int port, uint8_t data);

#ifdef __cplusplus
}
#endif

#endif
