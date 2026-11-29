/*
 * Bubble Bobble: the main and second CPUs, the microcontroller's ports and
 * the frame, after MAME's taito/bublbobl.cpp (bublbobl_maincpu_map,
 * subcpu_map, the bublbobl machine config) and bublbobl_m.cpp
 * (bankswitch_w, the 6801U4's port handlers, mcram_vect_r, common_sreset)
 * (license BSD-3-Clause, Chris Moore, Nicola Salmoria).
 *
 * The four CPUs run in turn, a line (384 cycles of the main CPU) at a time:
 * the main CPU, the second CPU, the microcontroller (64 of its cycles), the
 * sound CPU (192). MAME runs them 1/6000 s apart; the main and second CPUs
 * share RAM, and the microcontroller reads and writes the main CPU's RAM
 * through its ports.
 *
 * Interrupts: the second CPU's at the start of vblank (held until taken);
 * the microcontroller's IRQ1 during vblank (lines 240-15); the main CPU's
 * from the microcontroller (port 1 bit 6 falling), its vector the first byte
 * of the RAM they share, taken back by the acknowledge.
 */
#include "bb_internal.h"

bb_machine_t m;
z80_t bb_main, bb_sub, bb_snd;
#if BB_FRAME_STATS
uint32_t bb_prof[13];
#endif
int bb_video_mask = 1;

static int running_set = -1;

/* ---------------------------------------------------------------------------
 * Inputs (MAME's IN0, IN1, IN2; active low but the coins)
 * ------------------------------------------------------------------------ */

static uint8_t in0(void)
{
    uint8_t v = 0xf3; /* tilt and service released, no coin, the outputs high */
    if (m.inputs & BB_IN_COIN1)
        v |= 0x04;
    if (m.inputs & BB_IN_COIN2)
        v |= 0x08;
    if (m.inputs & BB_IN_SERVICE)
        v &= (uint8_t)~0x02;
    return v;
}

static uint8_t player(uint32_t in, uint32_t start)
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

static uint8_t in1(void) { return player(m.inputs & 0xff, BB_IN_START1); }
static uint8_t in2(void) { return player((m.inputs >> 8) & 0xff, BB_IN_START2); }

/* ---------------------------------------------------------------------------
 * The main CPU
 * ------------------------------------------------------------------------ */

void bb_map_bank(void)
{
    const uint8_t *b = m.part[BB_P_MAIN] + 0x10000 + (uint32_t)m.bank * 0x4000;
    for (int pg = 0; pg < 0x40; pg++)
        bb_main.rd_page[0x80 + pg] = (uint8_t *)(b + pg * 0x100);
}

/* bublbobl_bankswitch_w: bits 0-2 the ROM bank (bit 2 inverted), 4 the
 * second CPU's /RESET, 5 the microcontroller's, 6 the picture, 7 flip */
static void bankswitch_w(uint8_t data)
{
    m.bank = (uint8_t)((data ^ 4) & 7);
    bb_map_bank();
    const uint8_t sub_reset = !(data & 0x10), mcu_reset = !(data & 0x20);
    if (sub_reset && !m.sub_reset)
        z80_reset(&bb_sub);
    if (mcu_reset && !m.mcu_reset)
        bb_mcu_reset();
    m.sub_reset = sub_reset;
    m.mcu_reset = mcu_reset;
    m.video_enable = (data & 0x40) != 0;
    m.flip = (data & 0x80) != 0;
}

static uint8_t BB_HOT(main_read)(z80_t *cpu, uint16_t a)
{
    (void)cpu;
    if ((a & 0xff83) == 0xfa00) /* the sound CPU's latch (mirror 7c) */
    {
        m.sound_to_main_pending = 0;
        return m.sound_to_main;
    }
    if ((a & 0xff83) == 0xfa01) /* the semaphores */
        return (uint8_t)(0xfc | (m.main_to_sound_pending ? 2 : 0) | (m.sound_to_main_pending ? 1 : 0));
    return 0;
}

static void BB_HOT(main_write)(z80_t *cpu, uint16_t a, uint8_t v)
{
    (void)cpu;
    if ((a & 0xff83) == 0xfa00)
    {
        m.main_to_sound = v;
        m.main_to_sound_pending = 1;
        m.stats.latch_writes++;
        bb_sndcpu_update_nmi();
    }
    else if ((a & 0xff83) == 0xfa03)
        bb_sndcpu_set_reset(v != 0);
    else if ((a & 0xffc0) == 0xfb00) /* the second CPU's NMI */
    {
        z80_set_nmi_line(&bb_sub, 1);
        z80_set_nmi_line(&bb_sub, 0);
    }
    else if ((a & 0xffc0) == 0xfb40)
        bankswitch_w(v);
    /* fa80: the watchdog */
}

/* ---------------------------------------------------------------------------
 * The second CPU: its ROM, and the RAM it shares
 * ------------------------------------------------------------------------ */

static uint8_t sub_read(z80_t *cpu, uint16_t a)
{
    (void)cpu;
    (void)a;
    return 0;
}

static void sub_write(z80_t *cpu, uint16_t a, uint8_t v)
{
    (void)cpu;
    (void)a;
    (void)v;
}

/* ---------------------------------------------------------------------------
 * The microcontroller's ports (bublbobl_mcu_port*_w/r)
 * ------------------------------------------------------------------------ */

uint8_t BB_HOT(bb_mcu_port_r)(int port)
{
    if (port == 1)
        return in0();
    if (port == 3)
        return m.port3_in;
    return 0xff;
}

void BB_HOT(bb_mcu_port_w)(int port, uint8_t data)
{
    switch (port)
    {
    case 1:
        /* bit 6 falling: the main CPU's interrupt; bit 7: read (1) or write */
        if ((m.port1_out & 0x40) && !(data & 0x40))
        {
            m.main_irq = 1;
            bb_main.irq_vector = m.mcu_ram[0];
            z80_hold_irq(&bb_main, m.mcu_ram[0]);
            m.stats.main_irqs++;
        }
        m.port1_out = data;
        break;
    case 2:
        /* bits 0-3: address 8-11; bit 4 rising: the access */
        if (!(m.port2_out & 0x10) && (data & 0x10))
        {
            const unsigned address = m.port4_out | ((unsigned)(data & 0x0f) << 8);
            if (m.port1_out & 0x80)
            {
                if ((address & 0x0800) == 0)
                {
                    switch (address & 3)
                    {
                    case 0:
                        m.port3_in = m.dsw[BB_DIP_DSW0];
                        break;
                    case 1:
                        m.port3_in = m.dsw[BB_DIP_DSW1];
                        break;
                    case 2:
                        m.port3_in = in1();
                        break;
                    default:
                        m.port3_in = in2();
                        break;
                    }
                }
                else if ((address & 0x0c00) == 0x0c00)
                    m.port3_in = m.mcu_ram[address & 0x3ff];
                bb_mcu_is3();
            }
            else if ((address & 0x0c00) == 0x0c00)
                m.mcu_ram[address & 0x3ff] = m.port3_out;
        }
        m.port2_out = data;
        break;
    case 3:
        m.port3_out = data;
        break;
    case 4:
        m.port4_out = data;
        break;
    }
}

/* ---------------------------------------------------------------------------
 * Start and reset
 * ------------------------------------------------------------------------ */

void bb_init(bb_fmt_t fmt, int samplerate)
{
    (void)fmt;
    m.samplerate = samplerate;
}

static void map_main(void)
{
    z80_t *c = &bb_main;
    for (int pg = 0; pg < 256; pg++)
    {
        c->rd_page[pg] = NULL;
        c->wr_page[pg] = NULL;
    }
    for (int pg = 0; pg < 0x80; pg++)
        c->rd_page[pg] = (uint8_t *)(m.part[BB_P_MAIN] + pg * 0x100);
    bb_map_bank();
    for (int pg = 0; pg < 0x20; pg++)
        c->rd_page[0xc0 + pg] = c->wr_page[0xc0 + pg] = m.vram + pg * 0x100;
    for (int pg = 0; pg < 0x18; pg++)
        c->rd_page[0xe0 + pg] = c->wr_page[0xe0 + pg] = m.share1 + pg * 0x100;
    for (int pg = 0; pg < 2; pg++)
        c->rd_page[0xf8 + pg] = c->wr_page[0xf8 + pg] = m.pal + pg * 0x100;
    for (int pg = 0; pg < 4; pg++)
        c->rd_page[0xfc + pg] = c->wr_page[0xfc + pg] = m.mcu_ram + pg * 0x100;
    c->read = main_read;
    c->write = main_write;
}

static void map_sub(void)
{
    z80_t *c = &bb_sub;
    for (int pg = 0; pg < 256; pg++)
    {
        c->rd_page[pg] = NULL;
        c->wr_page[pg] = NULL;
    }
    for (int pg = 0; pg < 0x80; pg++)
        c->rd_page[pg] = (uint8_t *)(m.part[BB_P_SUB] + pg * 0x100);
    for (int pg = 0; pg < 0x18; pg++)
        c->rd_page[0xe0 + pg] = c->wr_page[0xe0 + pg] = m.share1 + pg * 0x100;
    c->read = sub_read;
    c->write = sub_write;
}

void bb_reset(void)
{
    if (running_set < 0)
        return;
    memset(m.vram, 0, sizeof(m.vram));
    memset(m.share1, 0, sizeof(m.share1));
    memset(m.pal, 0, sizeof(m.pal));
    memset(m.mcu_ram, 0, sizeof(m.mcu_ram));
    memset(m.sound_ram, 0, sizeof(m.sound_ram));
    m.main_irq = 0;
    m.main_to_sound = m.main_to_sound_pending = 0;
    m.sound_to_main = m.sound_to_main_pending = 0;
    m.sound_nmi_enable = 0;
    m.port1_out = m.port2_out = m.port3_out = m.port4_out = m.port3_in = 0;
    m.nevents = 0;
    memset(&m.stats, 0, sizeof(m.stats));
    z80_reset(&bb_main);
    z80_reset(&bb_sub);
    m.sub_reset = m.mcu_reset = 0;
    if (m.set == BB_SET_TOKIO)
        bb_tokio_reset();
    else
    {
        bb_mcu_reset();
        /* MAME's machine reset: /RESET clears the bank latch (the second CPU
         * and the microcontroller are held until the main CPU writes it) */
        bankswitch_w(0x00);
    }
    /* the sound reset is pulsed */
    bb_sndcpu_reset();
    bb_video_reset();
}

int bb_start(bb_set_id_t set, int variant, const uint8_t *const *parts, const uint32_t *part_sizes,
             bb_alloc_fn fast, bb_alloc_fn slow)
{
    (void)fast;
    (void)slow;
    m.set = set;
    m.variant = variant;
    for (int p = 0; p < BB_P_COUNT; p++)
    {
        m.part[p] = parts[p];
        m.part_size[p] = part_sizes[p];
    }
    bb_dip_defaults(set, variant, m.dsw);
    z80_init(&bb_main);
    z80_init(&bb_sub);
    if (set == BB_SET_TOKIO)
        bb_tokio_map();
    else
    {
        map_main();
        map_sub();
        bb_mcu_start(m.part[BB_P_MCU]);
    }
    bb_sndcpu_start();
    bb_video_start();
    running_set = set;
    bb_reset();
    return 1;
}

int bb_running(void) { return running_set; }

void bb_set_dips(const uint8_t *ports)
{
    for (int p = 0; p < BB_DIP_PORTS; p++)
        m.dsw[p] = ports[p];
}

/* ---------------------------------------------------------------------------
 * A frame
 * ------------------------------------------------------------------------ */

static uint32_t slice_start; /* the main CPU's cycle of the frame the line starts at */

uint32_t BB_HOT(bb_frame_cycle_now)(void) { return slice_start; }
void BB_HOT(bb_set_slice)(uint32_t cycle) { slice_start = cycle; }

void BB_HOT(bb_run_frame)(uint32_t inputs)
{
    if (running_set < 0)
        return;
    m.inputs = inputs;
    m.nevents = 0;
    if (m.set == BB_SET_TOKIO)
    {
        bb_tokio_run_frame();
        goto done;
    }

    /* vblank starts: the second CPU's interrupt, the microcontroller's IRQ1 */
    z80_hold_irq(&bb_sub, 0xff);
    m.stats.sub_irqs++;
    bb_mcu_set_irq1(1);
    m.stats.mcu_irqs++;

    for (int line = 0; line < BB_LINES; line++)
    {
        if (line == BB_VBLANK_LINES)
            bb_mcu_set_irq1(0); /* the picture starts: vblank ends */
        slice_start = (uint32_t)line * BB_LINE_CYCLES;
        bb_main.irq_vector = m.mcu_ram[0];
        BB_PROF_START(t0);
        z80_run(&bb_main, BB_LINE_CYCLES);
        BB_PROF_ADD(0, t0);
        BB_PROF_START(t1);
        if (!m.sub_reset)
            z80_run(&bb_sub, BB_LINE_CYCLES);
        BB_PROF_ADD(7, t1);
        BB_PROF_START(t2);
        if (!m.mcu_reset)
            bb_mcu_run(BB_LINE_CYCLES / BB_MCU_DIV);
        BB_PROF_ADD(10, t2);
        BB_PROF_START(t3);
        bb_sndcpu_run_to((uint32_t)(line + 1) * (BB_LINE_CYCLES / BB_SOUND_DIV));
        BB_PROF_ADD(11, t3);
    }
done:
    bb_sndcpu_frame_end();
    if ((uint32_t)m.nevents > m.stats.max_events)
        m.stats.max_events = (uint32_t)m.nevents;
    m.stats.main_pc = bb_main.pc.w;
    m.stats.sub_pc = bb_sub.pc.w;
    m.stats.sound_pc = bb_snd.pc.w;
    m.stats.mcu_pc = m.set == BB_SET_TOKIO ? bb_tokio_mcu_pc() : bb_mcu_pc();
    m.frame++;
}

int bb_take_events(const bb_event_t **events)
{
    *events = m.events;
    return m.nevents;
}

const bb_stats_t *bb_stats(void) { return &m.stats; }

/* the host harness's --sndcmds: a byte into the main CPU's latch to the
 * sound CPU, as the main CPU writes it */
void bb_debug_sound_command(uint8_t v)
{
    m.main_to_sound = v;
    m.main_to_sound_pending = 1;
    bb_sndcpu_update_nmi();
}

/* the host harness: the microcontroller's internal registers used */
void bb_debug_mcu_regs(uint32_t *written, uint32_t *read)
{
    *written = bb_mcu_regs_written();
    *read = bb_mcu_regs_read();
}

/* the host harness's --hash: the RAM, from the main CPU's to the sound
 * CPU's (contiguous in bb_machine_t) */
uint8_t *bb_debug_ram(uint32_t *size)
{
    *size = (uint32_t)((m.sound_ram + sizeof(m.sound_ram)) - m.vram);
    return m.vram;
}
