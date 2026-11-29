/*
 * The MC68705P5 (HMOS 6805), see m6805.h. After MAME's m6805.cpp,
 * 6805ops.hxx, m6805defs.h (Aaron Giles, Vas Crabb) and m68705.cpp (Vas
 * Crabb); license BSD-3-Clause.
 */
#include "m6805.h"

#include <string.h>

#include "../bb_port.h"

#define CFLAG 0x01
#define ZFLAG 0x02
#define NFLAG 0x04
#define IFLAG 0x08
#define HFLAG 0x10

#define ADDR_MASK 0x7ff
#define SP_MASK 0x7f
#define SP_LOW 0x60

#define VECTOR_TIMER 0x7f8
#define VECTOR_INT 0x7fa
#define VECTOR_SWI 0x7fc
#define VECTOR_RESET 0x7fe

#define INT_IRQ 1
#define INT_TIMER 2

/* the timer (m6805_timer) */
#define TIMER_PGM 0x01
#define TIMER_MOR 0x02
#define TIMER_NPC 0x04
#define SRC_CLOCK 0
#define SRC_CLOCK_TIMER 1
#define SRC_DISABLED 2
#define SRC_TIMER 3
#define TCR_PS 0x07
#define TCR_PSC 0x08
#define TCR_TIE 0x10
#define TCR_TIN 0x20
#define TCR_TIM 0x40
#define TCR_TIR 0x80
#define MOR_PS 0x07
#define MOR_TIE 0x10
#define MOR_CLS 0x20
#define MOR_TOPT 0x40

/* port C is four bits wide: the others read as ones */
static const uint8_t port_mask[3] = {0x00, 0x00, 0xf0};

/* MAME's s_hmos_cycles; 4 for the illegal opcodes */
#define XX 4
static const uint8_t cycles[256] = {
    /*      0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F */
    /*0*/ 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10,
    /*1*/ 7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,
    /*2*/ 4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,  4,
    /*3*/ 6,  XX, XX, 6,  6,  XX, 6,  6,  6,  6,  6,  XX, 6,  6,  XX, 6,
    /*4*/ 4,  XX, XX, 4,  4,  XX, 4,  4,  4,  4,  4,  XX, 4,  4,  XX, 4,
    /*5*/ 4,  XX, XX, 4,  4,  XX, 4,  4,  4,  4,  4,  XX, 4,  4,  XX, 4,
    /*6*/ 7,  XX, XX, 7,  7,  XX, 7,  7,  7,  7,  7,  XX, 7,  7,  XX, 7,
    /*7*/ 6,  XX, XX, 6,  6,  XX, 6,  6,  6,  6,  6,  XX, 6,  6,  XX, 6,
    /*8*/ 9,  6,  XX, 11, XX, XX, XX, XX, XX, XX, XX, XX, XX, XX, XX, XX,
    /*9*/ XX, XX, XX, XX, XX, XX, XX, 2,  2,  2,  2,  2,  2,  2,  XX, 2,
    /*A*/ 2,  2,  2,  2,  2,  2,  2,  XX, 2,  2,  2,  2,  XX, 8,  2,  XX,
    /*B*/ 4,  4,  4,  4,  4,  4,  4,  5,  4,  4,  4,  4,  3,  7,  4,  5,
    /*C*/ 5,  5,  5,  5,  5,  5,  5,  6,  5,  5,  5,  5,  4,  8,  5,  6,
    /*D*/ 6,  6,  6,  6,  6,  6,  6,  7,  6,  6,  6,  6,  5,  9,  6,  7,
    /*E*/ 5,  5,  5,  5,  5,  5,  5,  6,  5,  5,  5,  5,  4,  8,  5,  6,
    /*F*/ 4,  4,  4,  4,  4,  4,  4,  5,  4,  4,  4,  4,  3,  7,  4,  5,
};

/* ---------------------------------------------------------------------------
 * Interrupt lines (m6805_hmos_device::execute_set_input)
 * ------------------------------------------------------------------------ */

static void set_line(m6805_t *cpu, uint8_t bit, int state)
{
    if (((cpu->irq_state & bit) != 0) == (state != 0))
        return;
    if (state)
    {
        cpu->irq_state |= bit;
        cpu->pending |= bit;
    }
    else
    {
        cpu->irq_state &= (uint8_t)~bit;
        if (bit == INT_TIMER)
            cpu->pending &= (uint8_t)~bit; /* level-sensitive */
    }
}

void m6805_set_irq(m6805_t *cpu, int state) { set_line(cpu, INT_IRQ, state); }

/* ---------------------------------------------------------------------------
 * The timer/counter
 * ------------------------------------------------------------------------ */

static void timer_update(m6805_t *cpu, unsigned count)
{
    /* the timer input pin is left high: no edges */
    if (cpu->source == SRC_DISABLED)
        return;
    const unsigned prescale =
        (cpu->prescale & ((1u << cpu->divisor) - 1)) + (cpu->source == SRC_TIMER ? 0 : count);
    const unsigned decrements = prescale >> cpu->divisor;
    const int interrupt = (cpu->tdr ? (unsigned)cpu->tdr : 256u) <= decrements;
    cpu->prescale = (uint8_t)(prescale & 0x7f);
    cpu->tdr = (uint8_t)(cpu->tdr - decrements);
    if (interrupt)
    {
        cpu->tcr |= TCR_TIR;
        if (!(cpu->tcr & TCR_TIM))
            set_line(cpu, INT_TIMER, 1);
    }
}

/* the cycles before the timer's next zero crossing, or a large number */
static int32_t timer_cycles_left(const m6805_t *cpu)
{
    if (cpu->source == SRC_DISABLED || cpu->source == SRC_TIMER)
        return 0x7fffffff;
    const uint32_t pre = cpu->prescale & ((1u << cpu->divisor) - 1);
    return (int32_t)(((cpu->tdr ? (uint32_t)cpu->tdr : 256u) << cpu->divisor) - pre);
}

static void tcr_w(m6805_t *cpu, uint8_t data)
{
    if (cpu->options & TIMER_MOR)
        data |= TCR_TIE;
    if (cpu->options & TIMER_PGM)
    {
        cpu->divisor = data & TCR_PS;
        cpu->source = (uint8_t)((data & (TCR_TIN | TCR_TIE)) >> 4);
    }
    if ((data & TCR_PSC) && !(cpu->options & TIMER_NPC))
        cpu->prescale = 0;
    cpu->tcr = (uint8_t)((cpu->tcr & (data & TCR_TIR)) | (data & ~(TCR_TIR | TCR_PSC)));
    set_line(cpu, INT_TIMER, (cpu->tcr & TCR_TIR) && !(cpu->tcr & TCR_TIM));
}

static uint8_t tcr_r(const m6805_t *cpu)
{
    return (cpu->options & TIMER_MOR) ? (uint8_t)(cpu->tcr | TCR_PSC) : (uint8_t)(cpu->tcr & ~TCR_PSC);
}

/* ---------------------------------------------------------------------------
 * Ports
 * ------------------------------------------------------------------------ */

static void port_out(m6805_t *cpu, int n)
{
    /* port A is open drain with pull-ups: what is not driven low reads high */
    const uint8_t data = n == 0 ? (uint8_t)(cpu->latch[n] | ~cpu->ddr[n]) : cpu->latch[n];
    if (cpu->port_w)
        cpu->port_w(cpu, n, data);
}

static uint8_t port_read(m6805_t *cpu, int n)
{
    if (cpu->port_r)
        cpu->input[n] = (uint8_t)(cpu->port_r(cpu, n) & ~port_mask[n]);
    return (uint8_t)(port_mask[n] | (cpu->latch[n] & cpu->ddr[n]) | (cpu->input[n] & ~cpu->ddr[n]));
}

static void port_latch_w(m6805_t *cpu, int n, uint8_t data)
{
    data &= (uint8_t)~port_mask[n];
    const uint8_t diff = cpu->latch[n] ^ data;
    cpu->latch[n] = data;
    if (diff & cpu->ddr[n])
        port_out(cpu, n);
}

static void port_ddr_w(m6805_t *cpu, int n, uint8_t data)
{
    data &= (uint8_t)~port_mask[n];
    if (data != cpu->ddr[n])
    {
        cpu->ddr[n] = data;
        port_out(cpu, n);
    }
}

void m6805_port_input(m6805_t *cpu, int port, uint8_t data) { cpu->input[port] = (uint8_t)(data & ~port_mask[port]); }

/* ---------------------------------------------------------------------------
 * Memory
 * ------------------------------------------------------------------------ */

static uint8_t io_r(m6805_t *cpu, uint16_t a)
{
    cpu->read_io = 1;
    switch (a)
    {
    case 0x00:
    case 0x01:
    case 0x02:
        return port_read(cpu, a);
    case 0x08:
        cpu->read_tdr = 1;
        return cpu->tdr;
    case 0x09:
        return tcr_r(cpu);
    case 0x0b:
        return 0xff; /* the EPROM's programming control: idle */
    }
    return 0xff; /* no port D, the DDRs are write only */
}

static void io_w(m6805_t *cpu, uint16_t a, uint8_t v)
{
    switch (a)
    {
    case 0x00:
    case 0x01:
    case 0x02:
        port_latch_w(cpu, a, v);
        break;
    case 0x04:
    case 0x05:
    case 0x06:
        port_ddr_w(cpu, a - 4, v);
        break;
    case 0x08:
        cpu->tdr = v;
        break;
    case 0x09:
        tcr_w(cpu, v);
        break;
    }
}

static inline uint8_t rm(m6805_t *cpu, uint16_t a)
{
    a &= ADDR_MASK;
    if (a >= 0x80)
        return cpu->rom[a];
    if (a >= 0x10)
        return cpu->ram[a];
    return io_r(cpu, a);
}

static inline void wm(m6805_t *cpu, uint16_t a, uint8_t v)
{
    cpu->wrote = 1;
    a &= ADDR_MASK;
    if (a >= 0x80)
        return; /* the EPROM: written only in programming mode */
    if (a >= 0x10)
        cpu->ram[a] = v;
    else
        io_w(cpu, a, v);
}

static inline uint8_t imm(m6805_t *cpu) { return cpu->rom[cpu->pc++ & ADDR_MASK] ; }

static inline uint16_t rm16(m6805_t *cpu, uint16_t a) { return (uint16_t)((rm(cpu, a) << 8) | rm(cpu, (uint16_t)(a + 1))); }

static inline void push(m6805_t *cpu, uint8_t b)
{
    wm(cpu, cpu->s, b);
    if (--cpu->s < SP_LOW)
        cpu->s = SP_MASK;
}

static inline uint8_t pull(m6805_t *cpu)
{
    if (++cpu->s > SP_MASK)
        cpu->s = SP_LOW;
    return rm(cpu, cpu->s);
}

static inline void push_pc(m6805_t *cpu)
{
    push(cpu, (uint8_t)cpu->pc);
    push(cpu, (uint8_t)(cpu->pc >> 8));
}

static inline void pull_pc(m6805_t *cpu)
{
    const uint8_t hi = pull(cpu);
    cpu->pc = (uint16_t)((hi << 8) | pull(cpu));
}

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

void m6805_init(m6805_t *cpu, const uint8_t *rom)
{
    memset(cpu, 0, sizeof(*cpu));
    cpu->rom = rom;
    for (int n = 0; n < 3; n++)
        cpu->input[n] = (uint8_t)~port_mask[n];
    /* m68705_device::device_start: the timer set by the mask option
     * register, or by the program */
    const uint8_t mor = rom[0x784];
    cpu->divisor = 7;
    cpu->source = SRC_CLOCK;
    if (mor & MOR_TOPT)
    {
        cpu->options = TIMER_MOR;
        cpu->divisor = mor & MOR_PS;
        cpu->source = (uint8_t)((mor & (MOR_CLS | MOR_TIE)) >> 4);
    }
    else
        cpu->options = TIMER_PGM;
}

void m6805_reset(m6805_t *cpu)
{
    cpu->ea = 0;
    cpu->pc = 0;
    cpu->s = SP_MASK;
    cpu->a = cpu->x = 0;
    cpu->cc = IFLAG;
    cpu->pending = 0;
    cpu->icount = 0;
    cpu->spin.valid = 0;
    for (int n = 0; n < 3; n++)
        port_ddr_w(cpu, n, 0x00);
    cpu->prescale = 0x7f;
    cpu->tdr = 0xff;
    cpu->tcr = 0x7f;
    cpu->pc = rm16(cpu, VECTOR_RESET);
}

/* ---------------------------------------------------------------------------
 * Instructions (6805ops.hxx)
 * ------------------------------------------------------------------------ */

#define SET_NZ8(v) (cpu->cc |= (uint8_t)((((v) & 0x80) >> 5) | (((uint8_t)(v)) ? 0 : ZFLAG)))
#define SET_C8(r) (cpu->cc |= (uint8_t)(((r) >> 8) & 1))
#define CLR(f) (cpu->cc &= (uint8_t)~(f))

static void interrupt(m6805_t *cpu)
{
    push_pc(cpu);
    push(cpu, cpu->x);
    push(cpu, cpu->a);
    push(cpu, cpu->cc);
    cpu->cc |= IFLAG;
    if (cpu->pending & INT_IRQ)
    {
        cpu->pending &= (uint8_t)~INT_IRQ;
        cpu->pc = rm16(cpu, VECTOR_INT);
    }
    else
        cpu->pc = rm16(cpu, VECTOR_TIMER);
    cpu->icount -= 11;
    timer_update(cpu, 11);
}

/* the read-modify-write group (0x30-0x7f, by the low nibble) on t */
static inline uint8_t rmw(m6805_t *cpu, int op, uint8_t t)
{
    uint16_t r;
    switch (op)
    {
    case 0x0: /* NEG */
        r = (uint16_t)-t;
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        return (uint8_t)r;
    case 0x3: /* COM */
        t = (uint8_t)~t;
        CLR(NFLAG | ZFLAG);
        SET_NZ8(t);
        cpu->cc |= CFLAG;
        return t;
    case 0x4: /* LSR */
        CLR(NFLAG | ZFLAG | CFLAG);
        cpu->cc |= t & 1;
        t >>= 1;
        if (!t)
            cpu->cc |= ZFLAG;
        return t;
    case 0x6: /* ROR */
    {
        uint8_t v = (uint8_t)((cpu->cc & 1) << 7);
        CLR(NFLAG | ZFLAG | CFLAG);
        cpu->cc |= t & 1;
        v |= t >> 1;
        SET_NZ8(v);
        return v;
    }
    case 0x7: /* ASR */
        CLR(NFLAG | ZFLAG | CFLAG);
        cpu->cc |= t & 1;
        t = (uint8_t)((t >> 1) | (t & 0x80));
        SET_NZ8(t);
        return t;
    case 0x8: /* LSL */
        r = (uint16_t)(t << 1);
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        return (uint8_t)r;
    case 0x9: /* ROL */
        r = (uint16_t)((cpu->cc & 1) | (t << 1));
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        return (uint8_t)r;
    case 0xa: /* DEC */
        t--;
        CLR(NFLAG | ZFLAG);
        SET_NZ8(t);
        return t;
    case 0xc: /* INC */
        t++;
        CLR(NFLAG | ZFLAG);
        SET_NZ8(t);
        return t;
    case 0xd: /* TST */
        CLR(NFLAG | ZFLAG);
        SET_NZ8(t);
        return t;
    case 0xf: /* CLR */
        CLR(NFLAG | ZFLAG);
        cpu->cc |= ZFLAG;
        return 0;
    }
    return t; /* illegal */
}

static inline int branch_cond(m6805_t *cpu, int c)
{
    switch (c)
    {
    case 0:
        return 1; /* BRA */
    case 1:
        return !(cpu->cc & (CFLAG | ZFLAG)); /* BHI */
    case 2:
        return !(cpu->cc & CFLAG); /* BCC */
    case 3:
        return !(cpu->cc & ZFLAG); /* BNE */
    case 4:
        return !(cpu->cc & HFLAG); /* BHCC */
    case 5:
        return !(cpu->cc & NFLAG); /* BPL */
    case 6:
        return !(cpu->cc & IFLAG); /* BMC */
    default:
        return (cpu->irq_state & INT_IRQ) != 0; /* BIL: /INT low */
    }
}

static void execute(m6805_t *cpu, uint8_t op)
{
    const int hi = op >> 4, lo = op & 15;
    if (hi == 0x0) /* BRSET / BRCLR n, direct, rel */
    {
        const uint8_t r = rm(cpu, imm(cpu));
        const int8_t t = (int8_t)imm(cpu);
        const int bit = (r >> (lo >> 1)) & 1;
        if (!(lo & 1))
        {
            CLR(CFLAG);
            if (bit)
            {
                cpu->cc |= CFLAG;
                cpu->pc = (uint16_t)(cpu->pc + t);
            }
        }
        else
        {
            cpu->cc |= CFLAG;
            if (!bit)
            {
                CLR(CFLAG);
                cpu->pc = (uint16_t)(cpu->pc + t);
            }
        }
        return;
    }
    if (hi == 0x1) /* BSET / BCLR n, direct */
    {
        const uint16_t ea = imm(cpu);
        const uint8_t t = rm(cpu, ea), b = (uint8_t)(1u << (lo >> 1));
        wm(cpu, ea, (lo & 1) ? (uint8_t)(t & ~b) : (uint8_t)(t | b));
        return;
    }
    if (hi == 0x2) /* the relative branches: odd opcodes the opposite */
    {
        const int8_t t = (int8_t)imm(cpu);
        if (branch_cond(cpu, lo >> 1) == !(lo & 1))
            cpu->pc = (uint16_t)(cpu->pc + t);
        return;
    }
    if (hi >= 0x3 && hi <= 0x7)
    {
        if (lo == 1 || lo == 2 || lo == 5 || lo == 0xb || lo == 0xe)
            return; /* illegal */
        if (hi == 0x4)
        {
            cpu->a = rmw(cpu, lo, cpu->a);
            return;
        }
        if (hi == 0x5)
        {
            cpu->x = rmw(cpu, lo, cpu->x);
            return;
        }
        uint16_t ea;
        if (hi == 0x3)
            ea = imm(cpu);
        else if (hi == 0x6)
            ea = (uint16_t)(imm(cpu) + cpu->x);
        else
            ea = cpu->x;
        if (lo == 0xf) /* CLR: no read */
        {
            rmw(cpu, lo, 0);
            wm(cpu, ea, 0);
            return;
        }
        const uint8_t v = rmw(cpu, lo, rm(cpu, ea));
        if (lo != 0xd) /* TST only reads */
            wm(cpu, ea, v);
        return;
    }
    if (hi == 0x8)
    {
        switch (lo)
        {
        case 0x0: /* RTI */
            cpu->cc = pull(cpu);
            cpu->a = pull(cpu);
            cpu->x = pull(cpu);
            pull_pc(cpu);
            break;
        case 0x1: /* RTS */
            pull_pc(cpu);
            break;
        case 0x3: /* SWI */
            push_pc(cpu);
            push(cpu, cpu->x);
            push(cpu, cpu->a);
            push(cpu, cpu->cc);
            cpu->cc |= IFLAG;
            cpu->pc = rm16(cpu, VECTOR_SWI);
            break;
        }
        return;
    }
    if (hi == 0x9)
    {
        switch (lo)
        {
        case 0x7:
            cpu->x = cpu->a; /* TAX */
            break;
        case 0x8:
            CLR(CFLAG);
            break;
        case 0x9:
            cpu->cc |= CFLAG;
            break;
        case 0xa:
            CLR(IFLAG);
            break;
        case 0xb:
            cpu->cc |= IFLAG;
            break;
        case 0xc:
            cpu->s = SP_MASK; /* RSP */
            break;
        case 0xf:
            cpu->a = cpu->x; /* TXA */
            break;
        }
        return;
    }

    /* 0xa0-0xff: the register/memory group, by the high nibble's mode */
    if (hi == 0xa)
    {
        if (lo == 0x7 || lo == 0xc || lo == 0xf)
            return; /* illegal */
        if (lo == 0xd) /* BSR */
        {
            const int8_t t = (int8_t)imm(cpu);
            push_pc(cpu);
            cpu->pc = (uint16_t)(cpu->pc + t);
            return;
        }
    }
    uint16_t ea;
    switch (hi)
    {
    case 0xa:
        ea = cpu->pc++;
        break;
    case 0xb:
        ea = imm(cpu);
        break;
    case 0xc:
    {
        const uint8_t h = imm(cpu);
        ea = (uint16_t)((h << 8) | imm(cpu));
        break;
    }
    case 0xd:
    {
        const uint8_t h = imm(cpu);
        ea = (uint16_t)(((h << 8) | imm(cpu)) + cpu->x);
        break;
    }
    case 0xe:
        ea = (uint16_t)(imm(cpu) + cpu->x);
        break;
    default:
        ea = cpu->x;
        break;
    }
    uint16_t r;
    uint8_t t;
    switch (lo)
    {
    case 0x0: /* SUB */
        t = rm(cpu, ea);
        r = (uint16_t)(cpu->a - t);
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        cpu->a = (uint8_t)r;
        break;
    case 0x1: /* CMP */
        t = rm(cpu, ea);
        r = (uint16_t)(cpu->a - t);
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        break;
    case 0x2: /* SBC */
        t = rm(cpu, ea);
        r = (uint16_t)(cpu->a - t - (cpu->cc & 1));
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        cpu->a = (uint8_t)r;
        break;
    case 0x3: /* CPX */
        t = rm(cpu, ea);
        r = (uint16_t)(cpu->x - t);
        CLR(NFLAG | ZFLAG | CFLAG);
        SET_NZ8(r);
        SET_C8(r);
        break;
    case 0x4: /* AND */
        cpu->a &= rm(cpu, ea);
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->a);
        break;
    case 0x5: /* BIT */
        t = (uint8_t)(cpu->a & rm(cpu, ea));
        CLR(NFLAG | ZFLAG);
        SET_NZ8(t);
        break;
    case 0x6: /* LDA */
        cpu->a = rm(cpu, ea);
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->a);
        break;
    case 0x7: /* STA */
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->a);
        wm(cpu, ea, cpu->a);
        break;
    case 0x8: /* EOR */
        cpu->a ^= rm(cpu, ea);
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->a);
        break;
    case 0x9: /* ADC */
        t = rm(cpu, ea);
        r = (uint16_t)(cpu->a + t + (cpu->cc & 1));
        CLR(HFLAG | NFLAG | ZFLAG | CFLAG);
        cpu->cc |= (uint8_t)((cpu->a ^ t ^ r) & 0x10);
        SET_NZ8(r);
        SET_C8(r);
        cpu->a = (uint8_t)r;
        break;
    case 0xa: /* ORA */
        cpu->a |= rm(cpu, ea);
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->a);
        break;
    case 0xb: /* ADD */
        t = rm(cpu, ea);
        r = (uint16_t)(cpu->a + t);
        CLR(HFLAG | NFLAG | ZFLAG | CFLAG);
        cpu->cc |= (uint8_t)((cpu->a ^ t ^ r) & 0x10);
        SET_NZ8(r);
        SET_C8(r);
        cpu->a = (uint8_t)r;
        break;
    case 0xc: /* JMP */
        cpu->pc = ea;
        break;
    case 0xd: /* JSR */
        push_pc(cpu);
        cpu->pc = ea;
        break;
    case 0xe: /* LDX */
        cpu->x = rm(cpu, ea);
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->x);
        break;
    case 0xf: /* STX */
        CLR(NFLAG | ZFLAG);
        SET_NZ8(cpu->x);
        wm(cpu, ea, cpu->x);
        break;
    }
}

/* the opcodes that end a turn of a loop: BRSET/BRCLR, the relative
 * branches, JMP */
static inline int is_branch(uint8_t op) { return op < 0x10 || (op >= 0x20 && op < 0x30) || (op >= 0xbc && (op & 0x0f) == 0x0c); }

/* Passes as many whole turns of a loop of `period` cycles as end before the
 * run does and before the timer's next zero crossing. */
static int32_t skip_turns(m6805_t *cpu, int32_t period)
{
    int32_t turns = (cpu->icount - 1) / period;
    const int32_t left = timer_cycles_left(cpu);
    if (turns > (left - 1) / period)
        turns = (left - 1) / period;
    if (turns <= 0)
        return 0;
    cpu->icount -= turns * period;
    timer_update(cpu, (unsigned)(turns * period));
#if BB_Z80_COUNT
    cpu->skipped += (uint32_t)(turns * period);
#endif
    return turns * period;
}

static inline int deliverable(const m6805_t *cpu) { return cpu->pending && !(cpu->cc & IFLAG); }

/* At a backward branch: a turn of the loop that changed nothing (the
 * registers as a turn before, no write, the timer's counter not read, no
 * interrupt to take) is skipped, as many turns as end before the run does
 * and before the timer's next zero crossing. */
static void spin_check(m6805_t *cpu)
{
    if (cpu->spin.valid && cpu->spin.pc == cpu->pc && !cpu->wrote && !cpu->read_tdr && cpu->spin.a == cpu->a &&
        cpu->spin.x == cpu->x && cpu->spin.cc == cpu->cc && cpu->spin.s == cpu->s && !deliverable(cpu))
    {
        const int32_t period = cpu->spin.icount - cpu->icount;
        if (period > 0)
        {
            skip_turns(cpu, period);
            cpu->spin.confirmed = 1;
            cpu->spin.period = period;
            cpu->spin.io = cpu->read_io;
        }
    }
    else
    {
        cpu->spin.pc = cpu->pc;
        cpu->spin.a = cpu->a;
        cpu->spin.x = cpu->x;
        cpu->spin.cc = cpu->cc;
        cpu->spin.s = cpu->s;
        cpu->spin.valid = 1;
        cpu->spin.confirmed = 0;
    }
    /* the next turn is measured from here */
    cpu->spin.icount = cpu->icount;
    cpu->wrote = 0;
    cpu->read_tdr = 0;
    cpu->read_io = 0;
}

void m6805_run(m6805_t *cpu, int n)
{
    cpu->icount += n;
#if !BB_NO_SPIN
    if (cpu->spin.valid)
    {
        if (cpu->spin.io || cpu->wrote || cpu->read_tdr || cpu->read_io)
            cpu->spin.valid = 0; /* the board may have changed the ports */
        else
        {
            cpu->spin.icount += n;
            /* in a confirmed loop that reads nothing the board changes, with
             * no interrupt to take: whole turns pass from here, wherever
             * in the loop the CPU is */
            if (cpu->spin.confirmed && !deliverable(cpu))
                cpu->spin.icount -= skip_turns(cpu, cpu->spin.period);
        }
    }
#endif
    while (cpu->icount > 0)
    {
        if (cpu->pending && !(cpu->cc & IFLAG))
            interrupt(cpu);
        const uint16_t ppc = cpu->pc;
        const uint8_t op = imm(cpu);
        execute(cpu, op);
        const int c = cycles[op];
        cpu->icount -= c;
        timer_update(cpu, (unsigned)c);
#if BB_Z80_COUNT
        cpu->insns++;
#endif
#if !BB_NO_SPIN
        if (cpu->pc <= ppc && is_branch(op))
            spin_check(cpu);
#endif
    }
}
