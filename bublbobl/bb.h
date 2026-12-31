/*
 * Bubble Bobble and Tokio (Taito, 1986), the emulated board, for the Frens
 * family of RP2350 emulators.
 *
 * Plain C with no Pico dependencies: the same sources build for the board
 * and for the host harness in hosttest/.
 *
 * The board, after MAME's taito/bublbobl.cpp, bublbobl_m.cpp and
 * bublbobl_v.cpp (license BSD-3-Clause; Chris Moore, Nicola Salmoria):
 *   - a main Z80 at 6 MHz with the game, a second Z80 at 6 MHz that shares
 *     RAM with it, and a sound Z80 at 3 MHz;
 *   - a microcontroller: Bubble Bobble's MC6801U4 at 1 MHz, which reads the
 *     inputs and the DIP switches into the main CPU's shared RAM and raises
 *     its interrupt; Tokio's 68705 behind Taito's interface;
 *   - no tilemaps: one list of objects draws columns of 8x8 tiles, the
 *     backgrounds included, over pen 255;
 *   - 256 colours of 4 bits a component;
 *   - a YM2203 and (Bubble Bobble only) a YM3526.
 * The raster is 256x224 at 59.19 Hz; Tokio's monitor is turned (ROT90).
 *
 * Speed. One frame of the board runs per frame of the display (60 Hz).
 *
 * Video. The picture is drawn in bands of rows into the canvas of the
 * framework (bb_render_rows), from the machine's RAM as it is, right after a
 * frame (bb_run_frame), which ends at the start of vblank.
 *
 * Sound. The main CPU reads the sound CPU's latch back, so all four CPUs run
 * here, in bb_run_frame. The sound chips' timers and status are kept here
 * too; what the chips play is made elsewhere (bb_sound_frame, on core1 on
 * the board) from the frame's list of timestamped register writes.
 */
#ifndef BB_CORE_H
#define BB_CORE_H

#include <stdint.h>

#include "flashstore_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The raster. */
#define BB_W 256
#define BB_H 224

/* The games. */
typedef enum
{
    BB_SET_BUBLBOBL = 0,
    BB_SET_TOKIO,
    BB_SET_COUNT
} bb_set_id_t;

/* Pixel format of the canvas: RGB555. */
typedef enum
{
    BB_FMT_RGB555 = 0
} bb_fmt_t;

/* Inputs, active high: player 1 in the low byte, player 2 shifted by 8. */
#define BB_IN_LEFT 0x01
#define BB_IN_RIGHT 0x02
#define BB_IN_UP 0x04
#define BB_IN_DOWN 0x08
#define BB_IN_B1 0x10
#define BB_IN_B2 0x20
#define BB_IN_P2(b) ((uint32_t)(b) << 8)
#define BB_IN_START1 0x10000u
#define BB_IN_START2 0x20000u
#define BB_IN_COIN1 0x40000u
#define BB_IN_COIN2 0x80000u
#define BB_IN_SERVICE 0x100000u

/* --- File access, implemented by the board (FatFs) and the host (stdio) --- */

typedef void (*bb_dir_cb)(void *arg, const char *name, uint32_t size, int is_dir);

typedef struct
{
    void *ctx;
    /* Calls cb for every entry of dir; returns 0 when dir cannot be opened. */
    int (*list_dir)(void *ctx, const char *dir, bb_dir_cb cb, void *arg);
    void *(*open)(void *ctx, const char *path);
    uint32_t (*size)(void *ctx, void *file);
    /* Returns the number of bytes read, or -1. */
    int (*read_at)(void *ctx, void *file, uint32_t offset, void *buf, uint32_t len);
    void (*close)(void *ctx, void *file);
    /* The loader's scratch memory, all freed before it returns: the list of a
     * folder's files, a 4 KB read buffer and the inflate state (about 8 KB).
     * NULL for malloc and free. */
    void *(*alloc)(void *ctx, uint32_t size);
    void (*free)(void *ctx, void *p);
    /* Told of each file loaded, by its size: for a progress bar. NULL: nobody. */
    void (*loaded)(void *ctx, uint32_t size);
} bb_io_t;

/* --- The ROM sets ----------------------------------------------------------- */

/* The regions the files are loaded into, MAME's. */
typedef enum
{
    BB_R_MAIN = 0, /* the main Z80's program: 0000-7fff, then the banks */
    BB_R_SUB,      /* the second Z80's */
    BB_R_SOUND,    /* the sound Z80's */
    BB_R_MCU,      /* the microcontroller's internal ROM */
    BB_R_GFX,      /* the 8x8 tiles: two bit planes in each half (inverted) */
    BB_R_PROM,     /* the video PROM: the shapes of the object columns */
    BB_R_COUNT
} bb_region_t;

typedef struct
{
    const char *name; /* MAME's name, for messages */
    uint32_t crc;
    uint32_t size;
    uint8_t region;  /* bb_region_t */
    uint32_t offset; /* in the region */
    /* 0: every variant of the set needs the file; else the variants (bit v)
     * whose own file it is */
    uint16_t variants;
} bb_romfile_t;

#define BB_MAX_VARIANTS 8

/* The DIP switches, as rows of a menu. */
typedef enum
{
    BB_DIP_DSW0 = 0,
    BB_DIP_DSW1,
    BB_DIP_PORTS
} bb_dip_port_t;

typedef struct
{
    const char *label;        /* "Difficulty" */
    const char *help;         /* at most 40 characters */
    uint8_t port;             /* bb_dip_port_t */
    uint8_t mask;             /* its bits in that port */
    uint8_t count;            /* its choices */
    const char *const *names; /* what each choice is shown as */
    const uint8_t *values;    /* the bits of each choice */
} bb_dip_t;

typedef struct
{
    const char *title;   /* "Bubble Bobble" */
    const char *folder;  /* below /roms/arcade: "BUBLBOBL" */
    const char *mameset; /* "bublbobl": the zip the set is usually found in */
    /* The variants in order of preference: MAME's set names and what is shown
     * for each. */
    const char *variant_set[BB_MAX_VARIANTS];
    const char *variant_name[BB_MAX_VARIANTS];
    uint8_t nvariants;
    const bb_romfile_t *files;
    uint8_t nfiles;
    uint32_t region_size[BB_R_COUNT];
    const bb_dip_t *dips;
    uint8_t ndips;
    uint8_t dsw[BB_DIP_PORTS]; /* MAME's defaults */
    uint8_t vertical;          /* the monitor is turned (Tokio) */
} bb_set_info_t;

extern const bb_set_info_t bb_sets[BB_SET_COUNT];

/* The rows of a variant's DIP switches. */
const bb_dip_t *bb_variant_dips(bb_set_id_t set, int variant, int *count);

/* MAME's defaults of a variant's DIP switches. */
void bb_dip_defaults(bb_set_id_t set, int variant, uint8_t *ports);

/* A row's choice in ports, or -1 when the bits match none. */
int bb_dip_choice(const bb_dip_t *d, const uint8_t *ports);

/* Sets a row's choice in ports. */
void bb_dip_select(const bb_dip_t *d, uint8_t *ports, int choice);

/* A set of files: bit i for bb_sets[set].files[i]. */
typedef uint64_t bb_files_t;

/* The files a variant needs. */
bb_files_t bb_variant_files(bb_set_id_t set, int v);

/* The first variant (in the order of preference) whose files are all found,
 * or -1. */
int bb_variant_found(bb_set_id_t set, bb_files_t found);

/* The variant with the fewest files missing, for the message that names them. */
int bb_variant_nearest(bb_set_id_t set, bb_files_t found);

/* Which of a set's files are in dir (as zips or as files), by size and CRC32,
 * without loading them. */
bb_files_t bb_probe(bb_set_id_t set, const bb_io_t *io, const char *dir);

/* What the machine runs from, made by bb_load. */
typedef enum
{
    BB_P_MAIN = 0, /* the main Z80's program (0x30000) */
    BB_P_SUB,      /* the second Z80's */
    BB_P_SOUND,    /* the sound Z80's */
    BB_P_MCU,      /* the microcontroller's ROM */
    BB_P_TILES,    /* the 8x8 tiles, 4 bits a pixel: 8 rows of 32 bits */
    BB_P_PROM,     /* the video PROM */
    BB_P_COUNT
} bb_part_t;

/* Loads a variant's files from dir into what the machine runs from: memory
 * from alloc (PSRAM on the board), freed with free_fn when it fails. Returns
 * the files found; all of the variant's on success. */
bb_files_t bb_load(bb_set_id_t set, int v, const bb_io_t *io, const char *dir, void *(*alloc)(uint32_t),
                   void (*free_fn)(void *), const uint8_t **parts, uint32_t *part_sizes);

/* --- The flash store (boards without PSRAM; pico_shared's flashstore_core.h)
 * Finds the files in `want` as bb_probe does and notes in locs where each is,
 * so that the store can stream them again without a scan of the folders.
 * Returns the mask of the wanted files found. */
bb_files_t bb_locate(bb_set_id_t set, bb_files_t want, const bb_io_t *io, const char *dir, fs_locs_t *locs);

/* Each part's size in the flash store for the variant (0: none there). */
void bb_part_sizes(bb_set_id_t set, int v, uint32_t *sizes);

/* A window of a part, ofs..ofs+size-1, built in buf from the files
 * bb_locate found (rd reads them): the same bytes as bb_load makes.
 * Returns 1 when done. */
int bb_load_window(bb_set_id_t set, int v, const fs_reader_t *rd, const fs_locs_t *locs, fs_stream_t *st,
                   const uint8_t *extra, int part, uint32_t ofs, uint32_t size, uint8_t *buf);

/* The store's description of a version (bb_flash.c): its parts, and how to
 * build them, from dir through io. ctx must stay while s is used. */
typedef struct
{
    bb_set_id_t set;
    int variant;
    const bb_io_t *io;
    const char *dir;
    fs_reader_t rd;
} bb_flash_ctx_t;
void bb_flash_set(fs_set_t *s, bb_flash_ctx_t *ctx, bb_set_id_t set, int v, const bb_io_t *io,
                  const char *dir);

/* Once: the canvas format and the sound's sample rate. */
void bb_init(bb_fmt_t fmt, int samplerate);

/* Memory the machine asks for once at its start: fast (SRAM on the board)
 * for what it reads all the time, slow (PSRAM) for the rest. */
typedef void *(*bb_alloc_fn)(uint32_t size);

/* Starts a variant from what bb_load made. Returns 0 on failure. */
int bb_start(bb_set_id_t set, int variant, const uint8_t *const *parts, const uint32_t *part_sizes,
             bb_alloc_fn fast, bb_alloc_fn slow);

/* The set running, or -1. */
int bb_running(void);

/* The reset of the board (the DIP switches stay). */
void bb_reset(void);

/* The DIP switches (BB_DIP_PORTS bytes). */
void bb_set_dips(const uint8_t *ports);

/* --- A frame ---------------------------------------------------------------- */

/* The board's frame: 264 lines of 384 cycles of the main CPU (6 MHz). The
 * frame runs from the start of vblank (line 240) to the next. */
#define BB_LINES 264
#define BB_LINE_CYCLES 384
#define BB_MAIN_PER_FRAME (BB_LINES * BB_LINE_CYCLES)

/* Runs one frame of the board with these inputs (BB_IN_*). */
void bb_run_frame(uint32_t inputs);

/* A sound chip's register write in the frame, for bb_sound_frame: when (in
 * main CPU cycles of the frame), which chip and port, and the byte. */
typedef struct
{
    uint32_t cycle : 20;
    uint32_t kind : 4; /* BB_EV_* */
    uint32_t value : 8;
} bb_event_t;

#define BB_EV_YM2203_ADDR 0
#define BB_EV_YM2203_DATA 1
#define BB_EV_YM3526_ADDR 2
#define BB_EV_YM3526_DATA 3
#define BB_MAX_EVENTS 1024

/* The frame's events, in order; valid until the next bb_run_frame. */
int bb_take_events(const bb_event_t **events);

/* The sound of a frame from its events: n stereo samples (the same twice). */
void bb_sound_frame(const bb_event_t *events, int nevents, int16_t *audio, int n);

/* The sound chips' own reset (with bb_reset when they are rendered
 * elsewhere). */
void bb_sound_reset(void);

/* How the picture is drawn: the raster as it is (BB_W x BB_H; Tokio on a
 * monitor turned clockwise), turned half round (on one turned the other
 * way), or upright (Tokio's picture turned clockwise: BB_H wide, BB_W
 * tall). */
typedef enum
{
    BB_VIEW_RASTER = 0,
    BB_VIEW_TURNED,
    BB_VIEW_UPRIGHT
} bb_view_t;

void bb_set_view(bb_view_t view);

/* The view's width and height. */
int bb_view_w(void);
int bb_view_h(void);

/* Draws rows y0..y1-1 of the view into dst, pitch in pixels. */
void bb_render_rows(uint16_t *dst, int pitch, int y0, int y1);

/* Before the bands of a picture: the colours and the objects, from the
 * frame just run. */
void bb_render_begin(void);

/* --- Statistics, for the stats build and the host harness -------------------- */

typedef struct
{
    uint32_t main_pc, sub_pc, sound_pc, mcu_pc;
    uint32_t main_irqs, sub_irqs, sound_irqs, mcu_irqs;
    uint32_t latch_writes;
    uint32_t objects_drawn; /* the tiles drawn in the last picture */
    uint32_t tiles_dropped; /* tiles beyond the list's room, ever */
    uint32_t max_events, events_dropped;
    uint32_t spins;
} bb_stats_t;

const bb_stats_t *bb_stats(void);

/* The host harness: what is drawn (bit 0 the objects) */
extern int bb_video_mask;

#ifdef __cplusplus
}
#endif

#endif
