/*
 * Bubble Bobble's sound CPU, after MAME's taito/bublbobl.cpp (sound_map, the
 * bublbobl machine config) and bublbobl_m.cpp (common_sreset,
 * common_sound_semaphores_r) (license BSD-3-Clause, Chris Moore, Nicola
 * Salmoria), and the sound chips' timers: MAME's fm.cpp (YM2203, license
 * GPL-2.0-or-later, Jarek Burczynski, Tatsuyuki Satoh) and the YM3526's, as
 * pico-robocop keeps the YM3812's.
 *
 * Sound CPU (Z80, 3 MHz):
 *   0000-7fff  ROM
 *   8000-8fff  RAM
 *   9000-9fff  YM2203 (3 MHz), a0 = address bit 0
 *   a000-afff  YM3526 (3 MHz)
 *   b000-bfff  by address bits 0-1: 0 the main CPU's latch (read; clears it)
 *              and its own latch to the main CPU (write); 1 the semaphores
 *              (read), NMI enable set (write); 2 NMI enable clear (write)
 *   e000-ffff  no ROM (MAME's region: zeros)
 * IRQ: the YM2203's or the YM3526's interrupt. NMI: enabled AND the main
 * CPU's latch written and not read yet.
 *
 * The main CPU reads this CPU's latch back, so this CPU runs with the others
 * (bb_run_frame), and so do the chips' timers and status, which it waits on:
 * a run of the CPU ends at the next timer overflow, where the flag and the
 * interrupt come, and a write to a timer register ends the run it is in.
 * What the chips play is made elsewhere (bb_sound.c, core1 on the board)
 * from the frame's register writes, timestamped in main CPU cycles.
 */
#include "bb_internal.h"

#define T_YM2203_A 0
#define T_YM2203_B 1
#define T_YM3526_1 2
#define T_YM3526_2 3
#define NTIMERS 4

/* the YM3526's timers count every 4 x 72 and 16 x 72 clocks of the chip,
 * which runs at the CPU's clock */
#define OPL_T1_STEP 288u
#define OPL_T2_STEP 1152u

static struct
{
    uint32_t base;    /* the CPU's clock: the cycle its last run was given up to */
    uint32_t frame0;  /* the cycle the frame started at */

    /* the YM2203's address, timers and status (fm.cpp's OPN state) */
    uint8_t opn_addr, opn_ta_hi, opn_ta_lo, opn_tb, opn_mode, opn_status, opn_pres_sel;
    uint8_t ssg_regs[16];
    /* the YM3526's (rc_sound.c's YM3812) */
    uint8_t opl_addr, opl_t1, opl_t2, opl_ctrl, opl_status;

    uint8_t on[NTIMERS];
    uint32_t due[NTIMERS]; /* the CPU cycle of the next overflow */
} s;

static inline uint32_t BB_HOT(now)(void) { return s.base - (uint32_t)bb_snd.icount; }

/* Ends the CPU's current run after the instruction being run: the clocks it
 * has left are given back (now() stays where it is). */
static inline void BB_HOT(stop_run)(void)
{
    s.base = now();
    bb_snd.icount = 0;
}

static void BB_HOT(log_event)(int kind, uint8_t value)
{
    if (m.nevents >= BB_MAX_EVENTS)
    {
        m.stats.events_dropped++;
        return;
    }
    uint32_t cycle = (now() - s.frame0) * BB_SOUND_DIV;
    if (cycle >= BB_MAIN_PER_FRAME)
        cycle = BB_MAIN_PER_FRAME - 1;
    bb_event_t *e = &m.events[m.nevents++];
    e->cycle = cycle;
    e->kind = (uint32_t)kind;
    e->value = value;
}

/* ---------------------------------------------------------------------------
 * The chips' timers and interrupts
 * ------------------------------------------------------------------------ */

static const uint8_t opn_pres[4] = {2 * 12, 2 * 12, 6 * 12, 3 * 12};

static uint32_t BB_HOT(opn_ta_period)(void)
{
    const uint32_t ta = ((uint32_t)s.opn_ta_hi << 2) | (s.opn_ta_lo & 3);
    return (1024 - ta) * opn_pres[s.opn_pres_sel & 3];
}

static uint32_t BB_HOT(opn_tb_period)(void) { return 16u * (256u - s.opn_tb) * opn_pres[s.opn_pres_sel & 3]; }

static void BB_HOT(update_irq)(void)
{
    const int irq = (s.opn_status & 3) != 0 || (s.opl_status & 0x80) != 0;
    z80_set_irq_line(&bb_snd, irq);
}

static void BB_HOT(opl_update_irq)(void)
{
    const uint8_t was = s.opl_status & 0x80;
    if (s.opl_status & 0x60)
        s.opl_status |= 0x80;
    else
        s.opl_status &= 0x7f;
    if ((s.opl_status & 0x80) && !was)
        m.stats.sound_irqs++;
}

/* the overflows up to cycle t */
static void BB_HOT(timers_to)(uint32_t t)
{
    while (s.on[T_YM2203_A] && (int32_t)(t - s.due[T_YM2203_A]) >= 0)
    {
        if (s.opn_mode & 0x04)
        {
            if (!(s.opn_status & 3))
                m.stats.sound_irqs++;
            s.opn_status |= 0x01;
        }
        s.due[T_YM2203_A] += opn_ta_period();
    }
    while (s.on[T_YM2203_B] && (int32_t)(t - s.due[T_YM2203_B]) >= 0)
    {
        if (s.opn_mode & 0x08)
        {
            if (!(s.opn_status & 3))
                m.stats.sound_irqs++;
            s.opn_status |= 0x02;
        }
        s.due[T_YM2203_B] += opn_tb_period();
    }
    while (s.on[T_YM3526_1] && (int32_t)(t - s.due[T_YM3526_1]) >= 0)
    {
        if (!(s.opl_ctrl & 0x40))
            s.opl_status |= 0x40;
        s.due[T_YM3526_1] += (256u - s.opl_t1) * OPL_T1_STEP;
        opl_update_irq();
    }
    while (s.on[T_YM3526_2] && (int32_t)(t - s.due[T_YM3526_2]) >= 0)
    {
        if (!(s.opl_ctrl & 0x20))
            s.opl_status |= 0x20;
        s.due[T_YM3526_2] += (256u - s.opl_t2) * OPL_T2_STEP;
        opl_update_irq();
    }
    update_irq();
}

/* fm.cpp's set_timers (register 27): the flags' resets, the timers' loads */
static void BB_HOT(opn_mode_w)(uint8_t v, uint32_t t)
{
    if (v & 0x20)
        s.opn_status &= ~0x02;
    if (v & 0x10)
        s.opn_status &= ~0x01;
    if ((v & 2) && !(s.opn_mode & 2))
        s.due[T_YM2203_B] = t + opn_tb_period();
    if ((v & 1) && !(s.opn_mode & 1))
        s.due[T_YM2203_A] = t + opn_ta_period();
    s.on[T_YM2203_A] = v & 1;
    s.on[T_YM2203_B] = (v >> 1) & 1;
    s.opn_mode = v;
}

/* the YM3526's registers 2, 3 and 4 (rc_sound.c's opl_timer_write) */
static void BB_HOT(opl_timer_w)(uint8_t reg, uint8_t v, uint32_t t)
{
    switch (reg)
    {
    case 2:
        s.opl_t1 = v;
        break;
    case 3:
        s.opl_t2 = v;
        break;
    case 4:
        if (v & 0x80)
        {
            s.opl_status = 0; /* IRQ reset: the flags and the IRQ */
            break;
        }
        s.opl_ctrl = v;
        s.opl_status &= (uint8_t) ~(v & 0x60);
        if ((v & 1) && !s.on[T_YM3526_1])
            s.due[T_YM3526_1] = t + (256u - s.opl_t1) * OPL_T1_STEP;
        if ((v & 2) && !s.on[T_YM3526_2])
            s.due[T_YM3526_2] = t + (256u - s.opl_t2) * OPL_T2_STEP;
        s.on[T_YM3526_1] = v & 1;
        s.on[T_YM3526_2] = (v >> 1) & 1;
        opl_update_irq();
        break;
    }
}

/* ---------------------------------------------------------------------------
 * The CPU's memory
 * ------------------------------------------------------------------------ */

void BB_HOT(bb_sndcpu_update_nmi)(void)
{
    z80_set_nmi_line(&bb_snd, m.sound_nmi_enable && m.main_to_sound_pending);
}

/* the YM2203: the status (never busy); the SSG's registers */
static inline uint8_t BB_HOT(opn_read)(uint16_t a)
{
    if (!(a & 1))
        return s.opn_status;
    return s.opn_addr < 16 ? s.ssg_regs[s.opn_addr] : 0;
}

/* the main CPU's latch: read, its semaphore goes */
static uint8_t BB_HOT(latch_read)(z80_t *cpu)
{
    if (m.main_to_sound_pending)
    {
        m.main_to_sound_pending = 0;
        bb_sndcpu_update_nmi();
        z80_spin_break(cpu);
    }
    return m.main_to_sound;
}

static inline uint8_t semaphores(void)
{
    return (uint8_t)(0xfc | (m.main_to_sound_pending ? 2 : 0) | (m.sound_to_main_pending ? 1 : 0));
}

/* Tokio's map (tokio_sound_map): 9000 the latches, 9800 the semaphores,
 * a000 NMI enable clear, a800 set, b000-b001 the YM2203 */
static uint8_t BB_HOT(tk_snd_read)(z80_t *cpu, uint16_t a)
{
    switch (a)
    {
    case 0x9000:
        return latch_read(cpu);
    case 0x9800:
        return semaphores();
    case 0xb000:
    case 0xb001:
        return opn_read(a);
    }
    return 0;
}

static uint8_t BB_HOT(snd_read)(z80_t *cpu, uint16_t a)
{
    switch (a >> 12)
    {
    case 0x9:
        return opn_read(a);
    case 0xa: /* YM3526 */
        if (!(a & 1))
            return (uint8_t)(s.opl_status | 0x06);
        return 0xff;
    case 0xb:
        switch (a & 3)
        {
        case 0:
            return latch_read(cpu);
        case 1:
            return semaphores();
        }
        return 0xff;
    }
    return 0; /* e000-ffff: MAME's region holds zeros */
}

static void BB_HOT(opn_write)(z80_t *cpu, uint16_t a, uint8_t v)
{
    if (!(a & 1))
    {
        s.opn_addr = v;
        log_event(BB_EV_YM2203_ADDR, v);
        if (v >= 0x2d && v <= 0x2f) /* the prescaler: selected by the address */
        {
            if (v == 0x2d)
                s.opn_pres_sel |= 2;
            else if (v == 0x2e)
                s.opn_pres_sel |= 1;
            else
                s.opn_pres_sel = 0;
        }
        return;
    }
    log_event(BB_EV_YM2203_DATA, v);
    if (s.opn_addr < 16)
        s.ssg_regs[s.opn_addr] = v;
    else if (s.opn_addr >= 0x24 && s.opn_addr <= 0x27)
    {
        const uint32_t t = now();
        timers_to(t);
        if (s.opn_addr == 0x24)
            s.opn_ta_hi = v;
        else if (s.opn_addr == 0x25)
            s.opn_ta_lo = v;
        else if (s.opn_addr == 0x26)
            s.opn_tb = v;
        else
            opn_mode_w(v, t);
        update_irq();
        stop_run(); /* the next overflow has moved */
    }
    z80_spin_break(cpu);
}

static void BB_HOT(tk_snd_write)(z80_t *cpu, uint16_t a, uint8_t v)
{
    /* a write that changes nothing is no event for the polling loop
     * detector: the sound CPU's main loop clears the NMI enable and sets it
     * again on every turn, which with no command waiting leaves the NMI
     * line as it was */
    const uint8_t nmi_was = bb_snd.nmi_state;
    switch (a)
    {
    case 0x9000: /* to the main CPU */
        if (m.sound_to_main_pending && m.sound_to_main == v)
            return;
        m.sound_to_main = v;
        m.sound_to_main_pending = 1;
        break;
    case 0xa000:
    case 0xa800:
        m.sound_nmi_enable = a == 0xa800;
        bb_sndcpu_update_nmi();
        if (bb_snd.nmi_state == nmi_was)
            return;
        break;
    case 0xb000:
    case 0xb001:
        opn_write(cpu, a, v);
        return;
    default:
        return;
    }
    z80_spin_break(cpu);
}

static void BB_HOT(snd_write)(z80_t *cpu, uint16_t a, uint8_t v)
{
    const uint32_t t = now();
    switch (a >> 12)
    {
    case 0x9: /* YM2203 */
        opn_write(cpu, a, v);
        break;
    case 0xa: /* YM3526 */
        if (!(a & 1))
        {
            s.opl_addr = v;
            log_event(BB_EV_YM3526_ADDR, v);
            break;
        }
        log_event(BB_EV_YM3526_DATA, v);
        if (s.opl_addr >= 2 && s.opl_addr <= 4)
        {
            timers_to(t);
            opl_timer_w(s.opl_addr, v, t);
            update_irq();
            stop_run();
        }
        z80_spin_break(cpu);
        break;
    case 0xb:
        switch (a & 3)
        {
        case 0: /* to the main CPU */
            m.sound_to_main = v;
            m.sound_to_main_pending = 1;
            break;
        case 1:
            m.sound_nmi_enable = 1;
            bb_sndcpu_update_nmi();
            break;
        case 2:
            m.sound_nmi_enable = 0;
            bb_sndcpu_update_nmi();
            break;
        }
        z80_spin_break(cpu);
        break;
    }
}

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

/* All that the sound CPU sees outside its own ROM and RAM, for its polling
 * loop detector, which then follows a loop from one run to the next: the
 * main CPU's latch and the semaphores, the NMI enable and line, the chips'
 * status. */
static uint64_t BB_HOT(snd_spin_state)(void)
{
    return (uint64_t)m.main_to_sound | ((uint64_t)m.main_to_sound_pending << 8) |
           ((uint64_t)m.sound_to_main_pending << 9) | ((uint64_t)m.sound_nmi_enable << 10) |
           ((uint64_t)bb_snd.nmi_state << 11) | ((uint64_t)bb_snd.irq_state << 12) | ((uint64_t)s.opn_status << 16) |
           ((uint64_t)s.opl_status << 24) | ((uint64_t)m.sound_to_main << 32);
}

void bb_sndcpu_start(void)
{
    z80_t *c = &bb_snd;
    z80_init(c);
    for (int pg = 0; pg < 256; pg++)
    {
        c->rd_page[pg] = NULL;
        c->wr_page[pg] = NULL;
    }
    for (int pg = 0; pg < 0x80; pg++)
        c->rd_page[pg] = (uint8_t *)(m.part[BB_P_SOUND] + pg * 0x100);
    for (int pg = 0; pg < 0x10; pg++)
        c->rd_page[0x80 + pg] = c->wr_page[0x80 + pg] = m.sound_ram + pg * 0x100;
    c->spin_state = snd_spin_state;
    c->spin_keep = 1;
    c->read = m.set == BB_SET_TOKIO ? tk_snd_read : snd_read;
    c->write = m.set == BB_SET_TOKIO ? tk_snd_write : snd_write;
}

/* the chips' reset (common_sreset): their timers and status */
static void chips_reset(void)
{
    s.opn_addr = s.opn_ta_hi = s.opn_ta_lo = s.opn_tb = s.opn_mode = s.opn_status = 0;
    s.opn_pres_sel = 2;
    memset(s.ssg_regs, 0, sizeof(s.ssg_regs));
    s.opl_addr = s.opl_t1 = s.opl_t2 = s.opl_ctrl = s.opl_status = 0;
    for (int i = 0; i < NTIMERS; i++)
        s.on[i] = 0;
}

void bb_sndcpu_reset(void)
{
    s.base = s.frame0 = 0;
    bb_snd.icount = 0;
    chips_reset();
    m.sound_reset = 0;
    z80_reset(&bb_snd);
    z80_set_irq_line(&bb_snd, 0);
    bb_sndcpu_update_nmi();
}

/* common_sreset: asserting it resets the chips, takes the IRQ back, clears
 * the latch to the main CPU and the NMI enable; the CPU is held while it is */
void BB_HOT(bb_sndcpu_set_reset)(int state)
{
    if (state && !m.sound_reset)
    {
        chips_reset();
        m.sound_to_main_pending = 0;
        m.sound_nmi_enable = 0;
        log_event(BB_EV_YM2203_ADDR, 0xff); /* the chips' reset, for bb_sound.c: an */
        log_event(BB_EV_YM3526_ADDR, 0xff); /* address no register has */
        z80_reset(&bb_snd);
        update_irq();
        bb_sndcpu_update_nmi();
    }
    m.sound_reset = (uint8_t)(state != 0);
}

/* ---------------------------------------------------------------------------
 * Running
 * ------------------------------------------------------------------------ */

void BB_HOT(bb_sndcpu_run_to)(uint32_t target)
{
    const uint32_t end_cycle = s.frame0 + target;
    while ((int32_t)(end_cycle - now()) > 0)
    {
        if (m.sound_reset)
        {
            /* held: the time passes */
            s.base = end_cycle;
            bb_snd.icount = 0;
            bb_snd.spin.valid = 0;
            break;
        }
        uint32_t end = end_cycle;
        for (int i = 0; i < NTIMERS; i++)
            if (s.on[i] && (int32_t)(s.due[i] - end) < 0)
                end = s.due[i];
        if ((int32_t)(end - now()) <= 0)
            end = now() + 1;
        const int32_t n = (int32_t)(end - s.base);
        s.base = end;
        z80_run(&bb_snd, n);
        timers_to(now());
    }
}

void BB_HOT(bb_sndcpu_frame_end)(void)
{
    s.frame0 += BB_MAIN_PER_FRAME / BB_SOUND_DIV;
}
