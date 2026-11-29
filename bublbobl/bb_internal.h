/*
 * The Bubble Bobble core's shared state: bb.c (the CPUs and their memory
 * maps), bb_sndcpu.c (the sound CPU and the sound chips' timers), bb_mcu.cpp
 * (the microcontroller), bb_video.c (the picture).
 */
#ifndef BB_INTERNAL_H
#define BB_INTERNAL_H

#include <string.h>

#include "bb.h"
#include "bb_port.h"
#include "cpu/z80.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the main CPU's clock over the others' */
#define BB_SOUND_DIV 2 /* the sound Z80 at 3 MHz */
#define BB_MCU_DIV 6   /* the 6801's E clock at 1 MHz */
#define BB_TMCU_DIV 8  /* Tokio's 68705: 3 MHz, its cycles a quarter of that */

/* The frame starts at vblank, line 240; the picture is lines 16-239. */
#define BB_VBLANK_LINE 240
#define BB_PIC_TOP 16
#define BB_VBLANK_LINES (BB_LINES - BB_VBLANK_LINE + BB_PIC_TOP) /* 40 */

typedef struct
{
    int set, variant;
    const uint8_t *part[BB_P_COUNT];
    uint32_t part_size[BB_P_COUNT];
    uint8_t dsw[BB_DIP_PORTS];
    uint32_t inputs;
    int samplerate;

    /* the main CPU's RAM */
    uint8_t vram[0x2000];    /* c000-dfff: tile data c000-dcff, objects dd00-dfff */
    uint8_t share1[0x1800];  /* e000-f7ff, shared with the second CPU */
    uint8_t pal[0x200];      /* f800-f9ff: RGBx_444, big-endian */
    uint8_t mcu_ram[0x400];  /* fc00-ffff, shared with the microcontroller */
    uint8_t sound_ram[0x1000]; /* the sound CPU's 8000-8fff */

    /* the main CPU's latches */
    uint8_t bank;            /* the ROM bank at 8000-bfff */
    uint8_t video_enable, flip;
    uint8_t sub_reset, mcu_reset, sound_reset; /* held in reset */
    uint8_t main_irq;        /* the microcontroller's interrupt, until acknowledged */

    /* main <-> sound */
    uint8_t main_to_sound, main_to_sound_pending;
    uint8_t sound_to_main, sound_to_main_pending;
    uint8_t sound_nmi_enable;

    /* the microcontroller's ports (Bubble Bobble) */
    uint8_t port1_out, port2_out, port3_out, port4_out, port3_in;

    /* the frame */
    uint32_t frame;
    bb_event_t events[BB_MAX_EVENTS];
    int nevents;
    bb_stats_t stats;
} bb_machine_t;

extern bb_machine_t m;

/* BB_FRAME_STATS: cycles per part of a frame, from the board's cycle counter
 * (bb_cycles, main.cpp): 0 the main Z80, 7 the second, 10 the MCU, 11 the
 * sound Z80 (core0); 1 a frame's sound (core1), 2 its YM2203, 3 its YM3526;
 * 4 the drawing, 6 the object list */
#if BB_FRAME_STATS
extern uint32_t bb_prof[13];
uint32_t bb_cycles(void);
#define BB_PROF_START(t) const uint32_t t = bb_cycles()
#define BB_PROF_ADD(i, t) (bb_prof[i] += bb_cycles() - (t))
#else
#define BB_PROF_START(t) ((void)0)
#define BB_PROF_ADD(i, t) ((void)0)
#endif
extern z80_t bb_main, bb_sub, bb_snd;

/* bb.c: the main CPU's cycle of the frame now (during a slice: its start
 * plus what the CPU running has done) */
uint32_t bb_frame_cycle_now(void);
/* bb.c: the line's slice starts at this main CPU cycle of the frame */
void bb_set_slice(uint32_t cycle);
/* bb.c: the main CPU's ROM bank (m.bank) into its page table */
void bb_map_bank(void);

/* bb_tokio.c: Tokio's maps, microcontroller and frame */
void bb_tokio_map(void);
void bb_tokio_reset(void);
void bb_tokio_run_frame(void);
uint32_t bb_tokio_mcu_pc(void);

/* bb_mcu.cpp */
void bb_mcu_start(const uint8_t *rom);
void bb_mcu_reset(void);
void bb_mcu_run(int cycles);
void bb_mcu_set_irq1(int state);
void bb_mcu_is3(void);
uint32_t bb_mcu_pc(void);
uint32_t bb_mcu_regs_written(void);
uint32_t bb_mcu_regs_read(void);
/* bb.c: the microcontroller's ports */
uint8_t bb_mcu_port_r(int port);
void bb_mcu_port_w(int port, uint8_t data);

/* bb_sndcpu.c: the sound CPU's memory map, the chips' timers and status,
 * the frame's register writes (bb_event_t) */
void bb_sndcpu_start(void);
void bb_sndcpu_reset(void);
/* runs the sound CPU and the chips' timers up to its cycle `target` of the
 * frame (sound CPU cycles) */
void bb_sndcpu_run_to(uint32_t target);
void bb_sndcpu_frame_end(void);
/* the main CPU's side of the latches changed: the sound CPU's NMI */
void bb_sndcpu_update_nmi(void);
/* the sound reset line (bank bit or fa03): held while state */
void bb_sndcpu_set_reset(int state);

/* bb_video.c */
void bb_video_start(void);
void bb_video_reset(void);

#ifdef __cplusplus
}
#endif

#endif
