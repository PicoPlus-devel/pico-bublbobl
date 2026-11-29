/*
 * Tokio: the main and second CPUs' maps, the microcontroller behind Taito's
 * interface, and the frame, after MAME's taito/bublbobl.cpp (tokio_map,
 * tokio_map_mcu, tokio_subcpu_map, the tokio machine config) and
 * bublbobl_m.cpp (tokio_bankswitch_w, tokio_videoctrl_w) (license
 * BSD-3-Clause, Chris Moore, Nicola Salmoria), and shared/taito68705.cpp
 * (license BSD-3-Clause, David Haywood, Vas Crabb).
 *
 * Main CPU (Z80, 6 MHz): as Bubble Bobble's up to f9ff (ROM, the ROM bank at
 * 8000-bfff, the tile data and objects, the RAM shared with the second CPU,
 * the palette), then: fa00 the watchdog, fa03-fa07 DSW0, DSW1, IN0-IN2,
 * fa80 the bank latch, fb00 the video control, fb80 the second CPU's NMI,
 * fc00 the latches to and from the sound CPU, fe00 the microcontroller's.
 * Its interrupt and the second CPU's come at the start of vblank.
 *
 * Second CPU (Z80, 6 MHz): 0000-7fff ROM, 8000-97ff the shared RAM.
 *
 * Microcontroller (68705P5, 3 MHz: 750,000 cycles a second, 48 a line):
 * Taito's interface. A write by the main CPU latches the byte and sets the
 * host semaphore, which is the 68705's /INT; port B bit 1 low drives the
 * latch onto port A, its rising edge clears the semaphore; bit 2 falling
 * latches port A for the main CPU and sets the MCU semaphore, which the main
 * CPU's read clears. Port C: bit 0 the host semaphore, bit 1 the MCU
 * semaphore (low when set). The main CPU reads both semaphores in IN0.
 */
#include "bb_internal.h"

#include "cpu/m6805.h"

static m6805_t tmcu;

/* Taito's interface (taito68705_mcu_device) */
static struct
{
    uint8_t host_flag, mcu_flag, host_latch, mcu_latch;
    uint8_t pa_output, pb_output, latch_driven, reset_input;
} ti;

static uint32_t prev_inputs;

/* ---------------------------------------------------------------------------
 * Inputs (tokio_base, tokio)
 * ------------------------------------------------------------------------ */

static uint8_t tk_player(uint32_t in, uint32_t start)
{
    uint8_t v = 0xff;
    if (in & BB_IN_LEFT)
        v &= (uint8_t)~0x01;
    if (in & BB_IN_RIGHT)
        v &= (uint8_t)~0x02;
    if (in & BB_IN_DOWN)
        v &= (uint8_t)~0x04;
    if (in & BB_IN_UP)
        v &= (uint8_t)~0x08;
    if (in & BB_IN_B2)
        v &= (uint8_t)~0x10;
    if (in & BB_IN_B1)
        v &= (uint8_t)~0x20;
    if (m.inputs & start)
        v &= (uint8_t)~0x40;
    return v;
}

/* IN0: tilt and service (low), the coins (high, for one frame from the
 * press: MAME's PORT_IMPULSE(1)), the semaphores (low when set) */
static uint8_t tk_in0(void)
{
    const uint32_t pressed = m.inputs & ~prev_inputs;
    uint8_t v = 0xc3;
    if (pressed & BB_IN_COIN1)
        v |= 0x04;
    if (pressed & BB_IN_COIN2)
        v |= 0x08;
    if (m.inputs & BB_IN_SERVICE)
        v &= (uint8_t)~0x02;
    if (!ti.host_flag)
        v |= 0x10;
    if (!ti.mcu_flag)
        v |= 0x20;
    return v;
}

/* ---------------------------------------------------------------------------
 * Taito's interface
 * ------------------------------------------------------------------------ */

static void ti_irq(void) { m6805_set_irq(&tmcu, ti.host_flag); }

static uint8_t ti_data_r(void)
{
    ti.mcu_flag = 0;
    return ti.mcu_latch;
}

static void ti_data_w(uint8_t data)
{
    if (!ti.reset_input)
        ti.host_flag = 1;
    ti.host_latch = data;
    if (ti.latch_driven)
        m6805_port_input(&tmcu, 0, data);
    ti_irq();
}

static void ti_reset_w(int state)
{
    if (state && !ti.reset_input)
        m6805_reset(&tmcu); /* held in reset from here */
    ti.reset_input = (uint8_t)(state != 0);
    if (state)
    {
        ti.host_flag = 0;
        ti.mcu_flag = 0;
        ti_irq();
    }
}

/* port B: bit 1 (the host's latch onto port A, its rising edge clears the
 * host semaphore), bit 2 (falling: port A latched for the host, the MCU
 * semaphore set) */
static void ti_portb_w(uint8_t data)
{
    const uint8_t old_pa = (uint8_t)(ti.pa_output & (ti.latch_driven ? ti.host_latch : 0xff));
    if (data & 0x02)
    {
        ti.latch_driven = 0;
        m6805_port_input(&tmcu, 0, 0xff);
        if (!(ti.pb_output & 0x02))
        {
            ti.host_flag = 0;
            ti_irq();
        }
    }
    else
    {
        ti.latch_driven = 1;
        m6805_port_input(&tmcu, 0, ti.host_latch);
    }
    if (!(data & 0x04))
    {
        if (!ti.reset_input)
            ti.mcu_flag = 1;
        if (ti.pb_output & 0x04)
            ti.mcu_latch = old_pa;
    }
    ti.pb_output = data;
}

static uint8_t tmcu_port_r(m6805_t *cpu, int port)
{
    if (port == 2)
        return (uint8_t)((ti.host_flag ? 0x01 : 0x00) | (ti.mcu_flag ? 0x00 : 0x02) | 0xfc);
    return cpu->input[port];
}

static void tmcu_port_w(m6805_t *cpu, int port, uint8_t data)
{
    (void)cpu;
    if (port == 0)
        ti.pa_output = data;
    else if (port == 1)
        ti_portb_w(data);
}

/* ---------------------------------------------------------------------------
 * The main CPU
 * ------------------------------------------------------------------------ */

/* tokio_bankswitch_w: bits 0-2 the ROM bank, 3 the MCU's /RESET, 6 the
 * picture */
static void tk_bankswitch_w(uint8_t data)
{
    m.bank = data & 7;
    bb_map_bank();
    ti_reset_w(!(data & 0x08));
    m.video_enable = (data & 0x40) != 0;
}

static uint8_t BB_HOT(tk_main_read)(z80_t *cpu, uint16_t a)
{
    (void)cpu;
    switch (a)
    {
    case 0xfa03:
        return m.dsw[BB_DIP_DSW0];
    case 0xfa04:
        return m.dsw[BB_DIP_DSW1];
    case 0xfa05:
        return tk_in0();
    case 0xfa06:
        return tk_player(m.inputs & 0xff, BB_IN_START1);
    case 0xfa07:
        return tk_player((m.inputs >> 8) & 0xff, BB_IN_START2);
    case 0xfc00:
        m.sound_to_main_pending = 0;
        return m.sound_to_main;
    case 0xfe00:
        return ti_data_r();
    }
    return 0;
}

static void BB_HOT(tk_main_write)(z80_t *cpu, uint16_t a, uint8_t v)
{
    (void)cpu;
    switch (a)
    {
    case 0xfa80:
        tk_bankswitch_w(v);
        break;
    case 0xfb00:
        m.flip = (v & 0x80) != 0; /* bit 4 the coin lockout */
        break;
    case 0xfb80:
        z80_set_nmi_line(&bb_sub, 1);
        z80_set_nmi_line(&bb_sub, 0);
        break;
    case 0xfc00:
        m.main_to_sound = v;
        m.main_to_sound_pending = 1;
        m.stats.latch_writes++;
        bb_sndcpu_update_nmi();
        break;
    case 0xfe00:
        ti_data_w(v);
        break;
    }
    /* fa00: the watchdog */
}

static uint8_t tk_sub_read(z80_t *cpu, uint16_t a)
{
    (void)cpu;
    (void)a;
    return 0;
}

static void tk_sub_write(z80_t *cpu, uint16_t a, uint8_t v)
{
    (void)cpu;
    (void)a;
    (void)v;
}

/* ---------------------------------------------------------------------------
 * Life cycle and the frame
 * ------------------------------------------------------------------------ */

void bb_tokio_map(void)
{
    z80_t *c = &bb_main;
    for (int pg = 0; pg < 256; pg++)
        c->rd_page[pg] = c->wr_page[pg] = NULL;
    for (int pg = 0; pg < 0x80; pg++)
        c->rd_page[pg] = (uint8_t *)(m.part[BB_P_MAIN] + pg * 0x100);
    bb_map_bank();
    for (int pg = 0; pg < 0x20; pg++)
        c->rd_page[0xc0 + pg] = c->wr_page[0xc0 + pg] = m.vram + pg * 0x100;
    for (int pg = 0; pg < 0x18; pg++)
        c->rd_page[0xe0 + pg] = c->wr_page[0xe0 + pg] = m.share1 + pg * 0x100;
    for (int pg = 0; pg < 2; pg++)
        c->rd_page[0xf8 + pg] = c->wr_page[0xf8 + pg] = m.pal + pg * 0x100;
    c->read = tk_main_read;
    c->write = tk_main_write;

    c = &bb_sub;
    for (int pg = 0; pg < 256; pg++)
        c->rd_page[pg] = c->wr_page[pg] = NULL;
    for (int pg = 0; pg < 0x80; pg++)
        c->rd_page[pg] = (uint8_t *)(m.part[BB_P_SUB] + pg * 0x100);
    for (int pg = 0; pg < 0x18; pg++)
        c->rd_page[0x80 + pg] = c->wr_page[0x80 + pg] = m.share1 + pg * 0x100;
    c->read = tk_sub_read;
    c->write = tk_sub_write;

    m6805_init(&tmcu, m.part[BB_P_MCU]);
    tmcu.port_r = tmcu_port_r;
    tmcu.port_w = tmcu_port_w;
    /* taito68705_mcu_device_base::device_start */
    ti.latch_driven = 0;
    ti.reset_input = 0;
    ti.host_latch = ti.mcu_latch = ti.pa_output = ti.pb_output = 0xff;
}

void bb_tokio_reset(void)
{
    /* the interface's reset, then MAME's machine reset: the bank latch
     * cleared (the MCU held in reset), the video control too */
    ti.host_flag = ti.mcu_flag = 0;
    m6805_reset(&tmcu);
    ti_irq();
    ti.reset_input = 0;
    tk_bankswitch_w(0x00);
    m.flip = 0;
    prev_inputs = 0;
}

void BB_HOT(bb_tokio_run_frame)(void)
{
    /* vblank starts: the main and second CPUs' interrupts (held until
     * taken) */
    z80_hold_irq(&bb_main, 0xff);
    z80_hold_irq(&bb_sub, 0xff);
    m.stats.main_irqs++;
    m.stats.sub_irqs++;
    for (int line = 0; line < BB_LINES; line++)
    {
        bb_set_slice((uint32_t)line * BB_LINE_CYCLES);
        BB_PROF_START(t0);
        z80_run(&bb_main, BB_LINE_CYCLES);
        BB_PROF_ADD(0, t0);
        BB_PROF_START(t1);
        z80_run(&bb_sub, BB_LINE_CYCLES);
        BB_PROF_ADD(7, t1);
        BB_PROF_START(t2);
        if (!ti.reset_input)
            m6805_run(&tmcu, BB_LINE_CYCLES / BB_TMCU_DIV);
        BB_PROF_ADD(10, t2);
        BB_PROF_START(t3);
        bb_sndcpu_run_to((uint32_t)(line + 1) * (BB_LINE_CYCLES / BB_SOUND_DIV));
        BB_PROF_ADD(11, t3);
    }
    prev_inputs = m.inputs;
}

uint32_t bb_tokio_mcu_pc(void) { return tmcu.pc; }

#if BB_Z80_COUNT
void bb_tokio_mcu_counts(uint32_t *insns, uint32_t *skipped)
{
    *insns = tmcu.insns;
    *skipped = tmcu.skipped;
}
#endif
