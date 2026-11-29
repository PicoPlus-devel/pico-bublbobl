/*
 * Bubble Bobble's microcontroller, the MC6801U4 (cpu/m6801.cpp), for the
 * board in C (bb.c): its ports are the board's (bb.c's bb_mcu_port_*).
 */
#include "bb_internal.h"
#include "cpu/m6801.h"

static m6801_cpu mcu;

static uint8_t port_r(void *ctx, int port)
{
    (void)ctx;
    return bb_mcu_port_r(port);
}

static void port_w(void *ctx, int port, uint8_t data)
{
    (void)ctx;
    bb_mcu_port_w(port, data);
}

static uint8_t bus_read(void *ctx, uint16_t addr)
{
    (void)ctx;
    (void)addr;
    return 0xff; // single-chip mode: nothing outside the chip
}

static void bus_write(void *ctx, uint16_t addr, uint8_t data)
{
    (void)ctx;
    (void)addr;
    (void)data;
}

extern "C" void bb_mcu_start(const uint8_t *rom)
{
    for (int i = 0; i < 256; i++)
    {
        mcu.rd[i] = nullptr;
        mcu.wr[i] = nullptr;
    }
    mcu.read = bus_read;
    mcu.write = bus_write;
    mcu.port_r = port_r;
    mcu.port_w = port_w;
    mcu.ctx = nullptr;
    mcu.rom = rom;
    mcu.start();
}

extern "C" void bb_mcu_reset(void) { mcu.reset(); }
extern "C" void BB_HOT(bb_mcu_run)(int cycles) { mcu.run(cycles); }
extern "C" void BB_HOT(bb_mcu_set_irq1)(int state) { mcu.set_input(0, state); }
extern "C" void BB_HOT(bb_mcu_is3)(void) { mcu.is3_pulse(); }
extern "C" uint32_t bb_mcu_pc(void) { return mcu.pc(); }
extern "C" uint32_t bb_mcu_regs_written(void) { return mcu.reg_written; }
extern "C" uint32_t bb_mcu_regs_read(void) { return mcu.reg_read; }
#if BB_Z80_COUNT
extern "C" void bb_mcu_counts(uint32_t *insns, uint32_t *skipped, uint32_t *timer_events)
{
    *insns = mcu.insns;
    *skipped = mcu.skipped;
    *timer_events = mcu.timer_events;
}
#endif
