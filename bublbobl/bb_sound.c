/*
 * Bubble Bobble: what the sound chips play, after MAME's taito/bublbobl.cpp
 * (the bublbobl machine config: a YM2203 and a YM3526 at 3 MHz; license
 * BSD-3-Clause, Chris Moore, Nicola Salmoria).
 *
 * The sound CPU, the chips' timers and their status run with the other CPUs
 * (bb_sndcpu.c), which log every write to the chips' registers with the
 * main CPU's cycle of the frame. Here, a frame later (core1 on the board),
 * the writes are made at their sample of the frame, the chips rendered up to
 * each: the YM2203's FM and SSG (ym2203.c, ym_ssg.c), the YM3526 by
 * emu8950 (which is a YM3812: the YM3526 has no waveform select, so its
 * register 1 bit 5 and registers e0-f5 are left out).
 *
 * MAME's mix into one speaker: Bubble Bobble's YM2203 at 0.25 (its FM and
 * the SSG), the YM3526 at 0.50; Tokio's YM2203 alone, its SSG at 0.08 and
 * its FM at 1.0.
 *
 * From pico-robocop's rc_sound.c.
 */
#include "bb_internal.h"

#include "emu8950.h"
#include "ym2203.h"

#define YM2203_CLOCK 3000000
#define YM3526_CLOCK 3000000
#define OPL_RATE (YM3526_CLOCK / 72)

/* MAME's levels, of the chips' own full scale: fm.cpp's 16 bits for the FM,
 * 16382 for an SSG channel at full volume, emu8950 for the YM3526 */
#define BB_FM_GAIN_Q8 64     /* 0.25 */
#define BB_SSG_GAIN_Q15 8192 /* 0.25 */
#define OPL_GAIN_Q8 252      /* 0.50 of ymfm, which is 1.97 times emu8950 (pico-robocop) */
#define TK_FM_GAIN_Q8 256    /* 1.0 */
#define TK_SSG_GAIN_Q15 2621 /* 0.08 */

/* the whole mix, in Q8. Bubble Bobble: 2.2 times MAME's, whose loudest
 * sound command peaks at about 9800 (the host harness's --sndcmds over all
 * 255). Tokio: 1.43 times MAME's, as loud in play as Bubble Bobble (RMS 2721
 * against 1904 at MAME's level over a minute of the host harness's --play;
 * peaks then about 21,000). */
#define BB_MASTER_Q8 563
#define TK_MASTER_Q8 366

#define MAX_CHUNK 64

static struct
{
    ym2203_t ym;
    OPL *opl;
    uint8_t opl_addr;

    int16_t *out; /* the frame's output (stereo, the same twice) */
    int32_t fm_gain, ssg_gain, master; /* the game's mix */
    int nout, pos;

    /* the YM3526's step to the output rate: 16.16 position between its last
     * two samples */
    uint32_t opl_pos, opl_step;
    int32_t opl_prev, opl_cur;
} s;

/* the host harness: which chips are heard (bit 0 the YM2203's SSG, 1 its FM,
 * 2 the YM3526), and the writes to each */
int bb_snd_mask = 7;
uint32_t bb_snd_writes[2];
/* the host harness: writes that turn the YM3526's rhythm mode on (register
 * bd bit 5), which emu8950's fast form leaves out */
uint32_t bb_snd_rhythm;

/* Renders the chips up to sample `upto` of the frame, into the output. */
static void BB_HOT(render_upto)(int upto)
{
    if (upto > s.nout)
        upto = s.nout;
    while (s.pos < upto)
    {
        int n = upto - s.pos;
        if (n > MAX_CHUNK)
            n = MAX_CHUNK;
        int32_t acc[MAX_CHUNK];

        {
            int16_t ssg[MAX_CHUNK];
            int32_t fm[MAX_CHUNK];
            for (int j = 0; j < n; j++)
            {
                ssg[j] = 0;
                fm[j] = 0;
            }
            BB_PROF_START(t0);
            ym2203_render_ssg(&s.ym, ssg, n, (bb_snd_mask & 1) ? s.ssg_gain : 0);
            ym2203_render_fm(&s.ym, fm, n, (bb_snd_mask & 2) ? s.fm_gain : 0);
            for (int j = 0; j < n; j++)
                acc[j] = ssg[j] + fm[j];
            BB_PROF_ADD(2, t0);
        }

        /* the YM3526 at its own rate, stepped to the output rate: the
         * chunk's samples of the chip made first, exactly as many as the
         * chunk uses */
        if (s.opl)
        {
            BB_PROF_START(t1);
            int need = 0;
            uint32_t pos = s.opl_pos;
            for (int j = 0; j < n; j++)
            {
                while (pos >= 0x10000)
                {
                    pos -= 0x10000;
                    need++;
                }
                pos += s.opl_step;
            }
            int32_t chip[MAX_CHUNK + 2];
            if (need)
                OPL_calc_buffer_stereo(s.opl, chip, (uint32_t)need);
            int c = 0;
            const int32_t g = (bb_snd_mask & 4) ? OPL_GAIN_Q8 : 0;
            for (int j = 0; j < n; j++)
            {
                while (s.opl_pos >= 0x10000)
                {
                    s.opl_pos -= 0x10000;
                    s.opl_prev = s.opl_cur;
                    s.opl_cur = (int16_t)(chip[c++] & 0xffff);
                }
                const int32_t f = (int32_t)(s.opl_pos >> 4); /* 12 bits */
                const int32_t sm = s.opl_prev + (((s.opl_cur - s.opl_prev) * f) >> 12);
                acc[j] += (sm * g) >> 8;
                s.opl_pos += s.opl_step;
            }
            BB_PROF_ADD(3, t1);
        }

        int16_t *out = s.out + 2 * s.pos;
        for (int j = 0; j < n; j++)
        {
            int32_t v = (acc[j] * s.master) >> 8;
            if (v > 32767)
                v = 32767;
            else if (v < -32768)
                v = -32768;
            out[2 * j] = out[2 * j + 1] = (int16_t)v;
        }
        s.pos += n;
    }
}

static void chips_reset(void)
{
    ym2203_reset(&s.ym);
    if (s.opl)
        OPL_reset(s.opl);
    s.opl_addr = 0;
    s.opl_pos = 0x10000;
    s.opl_prev = s.opl_cur = 0;
}

static int started = -1; /* the set the chips are made for */

void bb_sound_reset(void)
{
    if (started != m.set)
    {
        ym2203_init(&s.ym, YM2203_CLOCK, (uint32_t)m.samplerate, (uint32_t)m.samplerate);
        const int tokio = m.set == BB_SET_TOKIO;
        if (!tokio && !s.opl)
        {
            s.opl = OPL_new(YM3526_CLOCK, OPL_RATE);
            s.opl_step = (uint32_t)(((uint64_t)OPL_RATE << 16) / (uint32_t)m.samplerate);
        }
        else if (tokio && s.opl)
        {
            OPL_delete(s.opl);
            s.opl = NULL;
        }
        s.fm_gain = tokio ? TK_FM_GAIN_Q8 : BB_FM_GAIN_Q8;
        s.ssg_gain = tokio ? TK_SSG_GAIN_Q15 : BB_SSG_GAIN_Q15;
        s.master = tokio ? TK_MASTER_Q8 : BB_MASTER_Q8;
        started = m.set;
    }
    chips_reset();
}

void BB_HOT(bb_sound_frame)(const bb_event_t *events, int nevents, int16_t *audio, int n)
{
    BB_PROF_START(t0);
    s.out = audio;
    s.nout = n;
    s.pos = 0;
    if (started != m.set)
        bb_sound_reset();
    for (int e = 0; e < nevents; e++)
    {
        render_upto((int)(((uint32_t)events[e].cycle * (uint32_t)n) / BB_MAIN_PER_FRAME));
        const uint8_t v = (uint8_t)events[e].value;
        switch (events[e].kind)
        {
        case BB_EV_YM2203_ADDR:
            if (v == 0xff)
                ym2203_reset(&s.ym); /* bb_sndcpu.c's mark of the chips' reset */
            else
                ym2203_write(&s.ym, 0, v);
            break;
        case BB_EV_YM2203_DATA:
            bb_snd_writes[0]++;
            ym2203_write(&s.ym, 1, v);
            break;
        case BB_EV_YM3526_ADDR:
            if (!s.opl)
                break;
            if (v == 0xff)
            {
                OPL_reset(s.opl);
                s.opl_addr = 0;
            }
            else
                s.opl_addr = v;
            break;
        case BB_EV_YM3526_DATA:
            if (!s.opl)
                break;
            bb_snd_writes[1]++;
            if (s.opl_addr >= 0xe0)
                break; /* no waveform select on the YM3526 */
            if (s.opl_addr >= 2 && s.opl_addr <= 4)
                break; /* the timers: kept by bb_sndcpu.c */
            if (s.opl_addr == 0xbd && (v & 0x20))
                bb_snd_rhythm++;
            OPL_writeReg(s.opl, s.opl_addr, s.opl_addr == 1 ? (uint8_t)(v & ~0x20) : v);
            break;
        }
    }
    render_upto(n);
    BB_PROF_ADD(1, t0);
}
