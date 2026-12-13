/*
 * Host harness for the Bubble Bobble core: loads a set through the same
 * loader as the firmware, runs it, dumps frames as PPM and the audio as WAV,
 * or plays it in a window (live mode).
 *
 *   ./hosttest/bb_host <romroot> [set] <frames> <dump-every-N> [outdir] [options]
 *
 * <romroot> holds the set folders as on the SD card (BUBLBOBL, TOKIO);
 * [set] is a folder or MAME's set name.
 *
 * Options:
 *   --variant N    the version of the set (see bb_sets.c); by default the
 *                  first one found
 *   --wav FILE     write the audio (stereo, 16-bit, 44.1 kHz)
 *   --coin F       insert a coin at frame F (held for 6 frames)
 *   --start F      press 1P start at frame F (held for 6 frames)
 *   --play F       from frame F: left and right in turn, button 1 often,
 *                  button 2 now and then
 *   --keys F:MASK  hold inputs MASK (BB_IN_*, hex) from frame F for 6 frames
 *   --hold MASK F G  hold inputs MASK (hex) from frame F to frame G
 *   --reset F      at frame F, reset the game (the settings menu's Reset)
 *   --sndmask MASK the sound chips heard: bit 0 the YM2203's SSG, 1 its FM,
 *                  2 the YM3526
 *   --sndcmds F    from frame F, sound commands 1, 2, ... 255 into the main
 *                  CPU's latch to the sound CPU, one every 300 frames (the
 *                  game's own still go too)
 *   --dsw0 N, --dsw1 N  the DIP switches instead of the set's defaults
 *   --store        run from a copy made by the flash store (pico_shared's
 *                  flashstore_core.c), each part compared with the loader's;
 *                  --window N: its window (default: the board's smallest)
 *   --hash FILE    write, per frame, a CRC32 of the RAM, for comparing two
 *                  builds of the core
 *   --video FILE   every frame, as raw RGB24 (320x240), for
 *                  ffmpeg -f rawvideo -pix_fmt rgb24 -s 320x240 -r 60 -i FILE
 *   --view N       the dumped frames as a view of the picture alone, at its
 *                  size (bb_view_t): 0 the raster (256x224), 1 the raster
 *                  turned half round, 2 upright (Tokio, 224x256); written as
 *                  outdir/view_NNNNN.ppm
 *   --watch ADDR   print a byte of the main CPU's RAM (c000-f7ff, hex) when
 *                  it changes; up to eight
 *
 * Built with DEFS=-DBB_Z80_COUNT=1 hosttest/build.sh, also:
 *   --count N      every N frames, the instructions each CPU ran a frame and
 *                  the cycles its polling loops were skipped
 *   --pchist CPU F the instructions of CPU (main, sub or sound) by address
 *                  from frame F on, the busiest printed at the end
 *
 * Every dumped frame is outdir/frame_NNNNN.ppm (320x240, the canvas the board
 * shows: the 256x224 raster in its middle). A summary line per second
 * reports the time spent per frame and what the machine did; at the end, the
 * microcontroller's internal registers the program used.
 *
 * Live mode (built with SDL2, see build.sh):
 *
 *   ./hosttest/bb_host <romroot> [set] [frames] [dump-every-N] [outdir] --live [options]
 *
 * shows the frames in a window, plays the sound and reads the keyboard, in
 * real time. --scale N sizes the window, --mute leaves the sound out. The
 * keys are those of a USB keyboard on the board (bb_input.c, a keyboard plays
 * as a NES pad): arrows joystick, Z or V button 1 (bubble), X or C button 2
 * (jump), A coin (when released), S start; also MAME's 5 coin, 1 start, 2 two
 * player start. Space pauses, N steps a frame while paused, Tab (held)
 * fast-forwards, F12 dumps the frame, Esc quits.
 *
 * From pico-robocop2's r2_host.c.
 */
#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

#include "bb.h"
#include "flashstore_host.h" /* --store */
#if BB_Z80_COUNT
#include "bb_internal.h"
void bb_mcu_counts(uint32_t *insns, uint32_t *skipped, uint32_t *timer_events);
void bb_tokio_mcu_counts(uint32_t *insns, uint32_t *skipped);
#endif
#include "bb_input.h"
#if HOST_SDL
#include "host_sdl.h"
#endif

#define SAMPLERATE 44100
#define SAMPLES_PER_FRAME (SAMPLERATE / 60)
#define CANVAS_W 320
#define CANVAS_H 240
#define MAX_KEYS 64

void bb_debug_sound_command(uint8_t v);
void bb_debug_mcu_regs(uint32_t *written, uint32_t *read);
extern int bb_snd_mask;
extern uint32_t bb_snd_writes[2];
extern uint32_t bb_snd_rhythm;

/* The machine's data is kept until the end: no leak reports for it. */
const char *__asan_default_options(void)
{
    return "detect_leaks=0";
}

/* --- stdio implementation of bb_io_t --------------------------------------- */

static int host_list_dir(void *ctx, const char *dir, bb_dir_cb cb, void *arg)
{
    (void)ctx;
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL)
    {
        if (e->d_name[0] == '.')
            continue;
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(path, &st) != 0)
            continue;
        cb(arg, e->d_name, (uint32_t)st.st_size, S_ISDIR(st.st_mode));
    }
    closedir(d);
    return 1;
}

static void *host_open(void *ctx, const char *path)
{
    (void)ctx;
    return fopen(path, "rb");
}

static uint32_t host_size(void *ctx, void *f)
{
    (void)ctx;
    long cur = ftell((FILE *)f);
    fseek((FILE *)f, 0, SEEK_END);
    long n = ftell((FILE *)f);
    fseek((FILE *)f, cur, SEEK_SET);
    return (uint32_t)n;
}

static int host_read_at(void *ctx, void *f, uint32_t ofs, void *buf, uint32_t len)
{
    (void)ctx;
    if (fseek((FILE *)f, ofs, SEEK_SET) != 0)
        return -1;
    return (int)fread(buf, 1, len, (FILE *)f);
}

static void host_close(void *ctx, void *f)
{
    (void)ctx;
    fclose((FILE *)f);
}

/* The loader's scratch memory, counted. */
static uint32_t scratch_now, scratch_peak;

static void *scratch_alloc(void *ctx, uint32_t size)
{
    (void)ctx;
    uint32_t *p = malloc(size + 8);
    p[0] = size;
    scratch_now += size;
    if (scratch_now > scratch_peak)
        scratch_peak = scratch_now;
    return p + 2;
}

static void scratch_free(void *ctx, void *p)
{
    (void)ctx;
    uint32_t *h = (uint32_t *)p - 2;
    scratch_now -= h[0];
    free(h);
}

static const bb_io_t io = {NULL,         host_list_dir, host_open,     host_size,
                           host_read_at, host_close,    scratch_alloc, scratch_free};

/* The machine's data: PSRAM on the board, counted. */
static uint32_t data_total;
static void *host_alloc(uint32_t size)
{
    data_total += size;
    return malloc(size);
}

static void *fast_alloc(uint32_t size) { return malloc(size); }

/* --- output helpers ------------------------------------------------------ */

static uint32_t rgb555(uint16_t p)
{
    return (uint32_t)(((p >> 10) & 0x1f) * 255 / 31) << 16 | (uint32_t)(((p >> 5) & 0x1f) * 255 / 31) << 8 |
           (uint32_t)((p & 0x1f) * 255 / 31);
}

static void put_rgb(FILE *f, const uint16_t *fb)
{
    static uint8_t rgb[CANVAS_W * CANVAS_H * 3];
    for (int i = 0; i < CANVAS_W * CANVAS_H; i++)
    {
        const uint32_t px = rgb555(fb[i]);
        rgb[3 * i] = (uint8_t)(px >> 16);
        rgb[3 * i + 1] = (uint8_t)(px >> 8);
        rgb[3 * i + 2] = (uint8_t)px;
    }
    fwrite(rgb, 3, CANVAS_W * CANVAS_H, f);
}

static void dump_frame(const char *outdir, int frame, const uint16_t *fb)
{
    char path[1100];
    snprintf(path, sizeof(path), "%s/frame_%05d.ppm", outdir, frame);
    FILE *f = fopen(path, "wb");
    if (!f)
        return;
    fprintf(f, "P6\n%d %d\n255\n", CANVAS_W, CANVAS_H);
    put_rgb(f, fb);
    fclose(f);
}

static void put16(FILE *f, uint16_t v)
{
    fputc(v & 0xff, f);
    fputc(v >> 8, f);
}

static void put32(FILE *f, uint32_t v)
{
    put16(f, v & 0xffff);
    put16(f, v >> 16);
}

static void wav_header(FILE *f, uint32_t samples)
{
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + samples * 4);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 2);
    put32(f, SAMPLERATE);
    put32(f, SAMPLERATE * 4);
    put16(f, 4);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, samples * 4);
}

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static int set_by_name(const char *s)
{
    for (int i = 0; i < BB_SET_COUNT; i++)
        if (!strcasecmp(s, bb_sets[i].folder) || !strcasecmp(s, bb_sets[i].mameset))
            return i;
    for (int i = 0; i < BB_SET_COUNT; i++)
        for (int v = 0; v < bb_sets[i].nvariants; v++)
            if (!strcasecmp(s, bb_sets[i].variant_set[v]))
                return i;
    return -1;
}

static uint32_t crc32_buf(uint32_t crc, const uint8_t *p, size_t n)
{
    crc = ~crc;
    while (n--)
    {
        crc ^= *p++;
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

/* --- main ---------------------------------------------------------------- */

int main(int argc, char **argv)
{
    /* the positional arguments come before the options */
    const char *pos[5] = {NULL};
    int npos = 0, a = 1;
    for (; a < argc && argv[a][0] != '-'; a++)
    {
        if (npos == 5)
        {
            fprintf(stderr, "unexpected argument %s\n", argv[a]);
            return 1;
        }
        pos[npos++] = argv[a];
    }
    int live = 0, mute = 0, scale = 0, variant = -1, reset_at = -1, sndcmds_from = -1, count_every = 0;
    int view = -1; /* --view: frames dumped as a view (bb_view_t), at its size */
    static uint16_t vbuf[256 * 256];
    int watch[8], nwatch = 0, watched[8];
    for (int i = 0; i < 8; i++)
        watched[i] = -1;
#if BB_Z80_COUNT
    static uint32_t hist[65536];
    z80_t *hist_cpu = NULL;
    int hist_from = 0;
#endif
    int coin_at = -1, start_at = -1, play_at = -1, dsw[BB_DIP_PORTS] = {-1, -1};
    int key_at[MAX_KEYS], nkeys = 0;
    uint32_t key_mask[MAX_KEYS], hold_bits = 0;
    int hold_from = -1, hold_to = -1;
    const char *wav_path = NULL, *hash_path = NULL, *video_path = NULL;
    int use_store = 0;          /* --store */
    uint32_t store_window = 0; /* --window */
    for (; a < argc; a++)
    {
        if (!strcmp(argv[a], "--view") && a + 1 < argc)
            view = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--count") && a + 1 < argc)
            count_every = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--watch") && a + 1 < argc && nwatch < 8)
            watch[nwatch++] = (int)strtol(argv[++a], NULL, 16); /* a main CPU address, c000-f7ff */
#if BB_Z80_COUNT
        else if (!strcmp(argv[a], "--pchist") && a + 2 < argc)
        {
            /* --pchist main|sub|sound FROM: the opcodes fetched by address
             * from frame FROM on, the busiest printed at the end */
            const char *w = argv[++a];
            hist_cpu = !strcmp(w, "main") ? &bb_main : !strcmp(w, "sub") ? &bb_sub : &bb_snd;
            hist_from = atoi(argv[++a]);
        }
#endif
        else if (!strcmp(argv[a], "--live"))
            live = 1;
        else if (!strcmp(argv[a], "--mute"))
            mute = 1;
        else if (!strcmp(argv[a], "--scale") && a + 1 < argc)
            scale = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--variant") && a + 1 < argc)
            variant = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--wav") && a + 1 < argc)
            wav_path = argv[++a];
        else if (!strcmp(argv[a], "--video") && a + 1 < argc)
            video_path = argv[++a];
        else if (!strcmp(argv[a], "--hash") && a + 1 < argc)
            hash_path = argv[++a];
        else if (!strcmp(argv[a], "--store"))
            use_store = 1;
        else if (!strcmp(argv[a], "--window") && a + 1 < argc)
            store_window = (uint32_t)atoi(argv[++a]);
        else if (!strcmp(argv[a], "--slots") && a + 1 < argc)
            fs_host_slots = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--coin") && a + 1 < argc)
            coin_at = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--start") && a + 1 < argc)
            start_at = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--play") && a + 1 < argc)
            play_at = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--reset") && a + 1 < argc)
            reset_at = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--sndcmds") && a + 1 < argc)
            sndcmds_from = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--sndmask") && a + 1 < argc)
            bb_snd_mask = (int)strtol(argv[++a], NULL, 0);
        else if (!strcmp(argv[a], "--dsw0") && a + 1 < argc)
            dsw[0] = (int)strtol(argv[++a], NULL, 0);
        else if (!strcmp(argv[a], "--dsw1") && a + 1 < argc)
            dsw[1] = (int)strtol(argv[++a], NULL, 0);
        else if (!strcmp(argv[a], "--hold") && a + 3 < argc)
        {
            hold_bits = (uint32_t)strtoul(argv[++a], NULL, 16);
            hold_from = atoi(argv[++a]);
            hold_to = atoi(argv[++a]);
        }
        else if (!strcmp(argv[a], "--keys") && a + 1 < argc && nkeys < MAX_KEYS)
        {
            if (sscanf(argv[++a], "%d:%x", &key_at[nkeys], &key_mask[nkeys]) == 2)
                nkeys++;
        }
        else
        {
            fprintf(stderr, "unknown option %s\n", argv[a]);
            return 1;
        }
    }
    if (npos < 1)
    {
        fprintf(stderr, "usage: %s <romroot> [set] <frames> <dump-every-N> [outdir] [options]\n", argv[0]);
        return 1;
    }
    const char *romroot = pos[0];
    int set = 0, k = 1;
    if (npos > 1 && !isdigit((unsigned char)pos[1][0]))
    {
        set = set_by_name(pos[1]);
        if (set < 0)
        {
            fprintf(stderr, "unknown set %s\n", pos[1]);
            return 1;
        }
        k = 2;
    }
    const int frames = npos > k ? atoi(pos[k]) : (live ? 1 << 30 : 600);
    const int every = npos > k + 1 ? atoi(pos[k + 1]) : 0;
    const char *outdir = npos > k + 2 ? pos[k + 2] : ".";

    /* the set */
    char dir[1024];
    snprintf(dir, sizeof(dir), "%s/%s", romroot, bb_sets[set].folder);
    const bb_set_info_t *si = &bb_sets[set];
    const bb_files_t found = bb_probe((bb_set_id_t)set, &io, dir);
    printf("%-17s %d of %d files found\n", si->title, __builtin_popcountll(found), si->nfiles);
    if (variant < 0)
        variant = bb_variant_found((bb_set_id_t)set, found);
    if (variant < 0)
    {
        const int near = bb_variant_nearest((bb_set_id_t)set, found);
        const bb_files_t missing = bb_variant_files((bb_set_id_t)set, near) & ~found;
        printf("%s is incomplete; for %s these are missing:\n", si->title, si->variant_set[near]);
        for (int i = 0; i < si->nfiles; i++)
            if (missing & ((bb_files_t)1 << i))
                printf("  %s (crc %08x)\n", si->files[i].name, si->files[i].crc);
        return 2;
    }
    const uint8_t *parts[BB_P_COUNT];
    uint32_t part_sizes[BB_P_COUNT];
    double t0 = now_s();
    if (bb_load((bb_set_id_t)set, variant, &io, dir, host_alloc, free, parts, part_sizes) !=
        bb_variant_files((bb_set_id_t)set, variant))
    {
        printf("%s (%s): loading failed\n", si->title, si->variant_set[variant]);
        return 2;
    }
    const double t_load = now_s() - t0;
    if (use_store)
    {
        /* the same version copied by the flash store into a flash of its own,
         * compared with the loader's parts, and run from there: the board
         * without PSRAM */
        static fs_set_t fset;
        static bb_flash_ctx_t fctx;
        bb_flash_set(&fset, &fctx, (bb_set_id_t)set, variant, &io, dir);
        const uint8_t *sparts[FS_MAX_PARTS];
        uint32_t ssizes[FS_MAX_PARTS];
        if (fs_host_copy(&fset, store_window, parts, part_sizes, sparts, ssizes))
            return 2;
        for (int p = 0; p < BB_P_COUNT; p++)
            if (ssizes[p]) /* else the loader's: the game's RAM, not in the store */
            {
                parts[p] = sparts[p];
                part_sizes[p] = ssizes[p];
            }
    }
    bb_init(BB_FMT_RGB555, SAMPLERATE);
    if (!bb_start((bb_set_id_t)set, variant, parts, part_sizes, fast_alloc, host_alloc))
    {
        printf("start failed\n");
        return 2;
    }
    uint8_t dips[BB_DIP_PORTS];
    bb_dip_defaults((bb_set_id_t)set, variant, dips);
    for (int p = 0; p < BB_DIP_PORTS; p++)
        if (dsw[p] >= 0)
            dips[p] = (uint8_t)dsw[p];
    bb_set_dips(dips);
    bb_sound_reset();
    printf("%s (%s, %s): loaded in %.0f ms (%u KB of data, %u bytes of scratch at most)\n", si->title,
           si->variant_set[variant], si->variant_name[variant], t_load * 1000, data_total / 1024, scratch_peak);

    FILE *wav = NULL;
    if (wav_path)
    {
        wav = fopen(wav_path, "wb");
        if (wav)
            wav_header(wav, 0);
    }
    FILE *video = video_path ? fopen(video_path, "wb") : NULL;
    FILE *hash = hash_path ? fopen(hash_path, "w") : NULL;

    static uint16_t fb[CANVAS_W * CANVAS_H];
    int16_t audio[2 * SAMPLES_PER_FRAME];
    uint32_t total_samples = 0;
    double t_emu = 0, t_snd = 0, t_render = 0, t_emu_max = 0;
    int peak = 0;
#if HOST_SDL
    static uint32_t px[CANVAS_W * CANVAS_H];
    if (live && !hsdl_init(CANVAS_W, CANVAS_H, 0, scale ? scale : 3, !mute, 16667))
        return 1;
#else
    (void)scale;
    (void)mute;
    if (live)
    {
        fprintf(stderr, "built without SDL2: no live mode\n");
        return 1;
    }
#endif

    bb_pads_t pads;
    bb_pads_reset(&pads);
    pads.wait_release = 0;
    uint32_t pad = 0; /* live: the keyboard */
    int quit = 0;
    for (int f = 0; f < frames && !quit; f++)
    {
        int settings = 0, fps = 0;
        uint32_t in = bb_pads_map(&pads, pad, 0, bb_pads_roles(pad, 0), 0, 0, &settings, &fps);
        if (settings || f == reset_at)
        {
            printf("frame %d: reset\n", f);
            bb_reset();
            bb_sound_reset();
            bb_pads_reset(&pads);
        }
        if (coin_at >= 0 && f >= coin_at && f < coin_at + 6)
            in |= BB_IN_COIN1;
        if (start_at >= 0 && f >= start_at && f < start_at + 6)
            in |= BB_IN_START1;
        for (int i = 0; i < nkeys; i++)
            if (f >= key_at[i] && f < key_at[i] + 6)
                in |= key_mask[i];
        if (hold_from >= 0 && f >= hold_from && f < hold_to)
            in |= hold_bits;
        if (play_at >= 0 && f >= play_at)
        {
            const int p = f - play_at;
            in |= ((p / 50) & 1) ? BB_IN_LEFT : BB_IN_RIGHT;
            if ((p & 15) < 4)
                in |= BB_IN_B1;
            if ((p % 70) < 6)
                in |= BB_IN_B2;
        }
        if (sndcmds_from >= 0 && f >= sndcmds_from && (f - sndcmds_from) % 300 == 0)
        {
            const int cmd = (f - sndcmds_from) / 300 + 1;
            if (cmd < 256)
                bb_debug_sound_command((uint8_t)cmd);
        }

#if BB_Z80_COUNT
        if (hist_cpu && f == hist_from)
            hist_cpu->hist = hist;
#endif
        double ta = now_s();
        bb_run_frame(in);
        double tb = now_s();
        if (nwatch)
        {
            /* --watch: a byte of the main CPU's RAM (c000-f7ff, the tile
             * data, objects and shared RAM, contiguous here), when it changes */
            extern uint8_t *bb_debug_ram(uint32_t *size);
            uint32_t size;
            const uint8_t *ram = bb_debug_ram(&size);
            for (int i = 0; i < nwatch; i++)
            {
                const int v = ram[watch[i] - 0xc000];
                if (v != watched[i])
                {
                    printf("frame %d: %04x = %02x\n", f, watch[i], v);
                    watched[i] = v;
                }
            }
        }
#if BB_Z80_COUNT
        if (count_every > 0 && (f + 1) % count_every == 0)
        {
            /* per frame over the window: opcodes, cycles skipped by the
             * polling-loop detector, loops skipped */
            static uint32_t pi[3], ps[3], pn[3], mi, ms, mt;
            const z80_t *c[3] = {&bb_main, &bb_sub, &bb_snd};
            const char *nm[3] = {"main", "sub", "sound"};
            printf("frame %d, a frame:", f + 1);
            for (int i = 0; i < 3; i++)
            {
                printf(" %s %u ops %u skipped %u spins;", nm[i], (c[i]->insns - pi[i]) / count_every,
                       (c[i]->skipped - ps[i]) / count_every, (c[i]->spins - pn[i]) / count_every);
                pi[i] = c[i]->insns;
                ps[i] = c[i]->skipped;
                pn[i] = c[i]->spins;
            }
            uint32_t a1, a2, a3 = 0;
            if (set == BB_SET_TOKIO)
                bb_tokio_mcu_counts(&a1, &a2);
            else
                bb_mcu_counts(&a1, &a2, &a3);
            printf(" mcu %u ops %u skipped %u timer events\n", (a1 - mi) / count_every, (a2 - ms) / count_every,
                   (a3 - mt) / count_every);
            mi = a1;
            ms = a2;
            mt = a3;
        }
#endif
        const bb_event_t *ev;
        const int nev = bb_take_events(&ev);
        bb_sound_frame(ev, nev, audio, SAMPLES_PER_FRAME);
        double tc = now_s();
        bb_render_begin();
        for (int i = 0; i < CANVAS_W * CANVAS_H; i++)
            fb[i] = 0;
        for (int y = 0; y < BB_H; y += 16) /* in bands, as the board draws */
            bb_render_rows(fb + (y + (CANVAS_H - BB_H) / 2) * CANVAS_W + (CANVAS_W - BB_W) / 2, CANVAS_W, y, y + 16);
        double td = now_s();
        t_emu += tb - ta;
        t_snd += tc - tb;
        t_render += td - tc;
        if (tb - ta > t_emu_max)
            t_emu_max = tb - ta;
        for (int i = 0; i < 2 * SAMPLES_PER_FRAME; i++)
            if (abs(audio[i]) > peak)
                peak = abs(audio[i]);

        if (wav)
        {
            fwrite(audio, 4, SAMPLES_PER_FRAME, wav);
            total_samples += SAMPLES_PER_FRAME;
        }
        if (video)
            put_rgb(video, fb);
        if (hash)
        {
            extern uint8_t *bb_debug_ram(uint32_t *size);
            uint32_t size;
            const uint8_t *ram = bb_debug_ram(&size);
            fprintf(hash, "%d %08x\n", f, crc32_buf(0, ram, size));
        }
        if (every > 0 && f % every == 0)
        {
            if (view >= 0)
            {
                /* --view: the view alone, at its size */
                bb_set_view((bb_view_t)view);
                bb_render_begin();
                const int vw = bb_view_w(), vh = bb_view_h();
                for (int y = 0; y < vh; y += 16)
                    bb_render_rows(vbuf + y * vw, vw, y, y + 16);
                bb_set_view(BB_VIEW_RASTER);
                bb_render_begin();
                char path[1100];
                snprintf(path, sizeof(path), "%s/view_%05d.ppm", outdir, f);
                FILE *vf = fopen(path, "wb");
                if (vf)
                {
                    fprintf(vf, "P6\n%d %d\n255\n", vw, vh);
                    for (int i = 0; i < vw * vh; i++)
                    {
                        const uint16_t c = vbuf[i];
                        const uint8_t r = (uint8_t)(((c >> 10) & 31) * 255 / 31), g = (uint8_t)(((c >> 5) & 31) * 255 / 31),
                                      b = (uint8_t)((c & 31) * 255 / 31);
                        fputc(r, vf);
                        fputc(g, vf);
                        fputc(b, vf);
                    }
                    fclose(vf);
                }
            }
            else
                dump_frame(outdir, f, fb);
        }
#if HOST_SDL
        if (live)
        {
            int events = 0;
            pad = hsdl_poll(&events);
            if (events & HSDL_EV_QUIT)
                quit = 1;
            if (events & HSDL_EV_DUMP)
                dump_frame(outdir, f, fb);
            for (int i = 0; i < CANVAS_W * CANVAS_H; i++)
                px[i] = rgb555(fb[i]);
            hsdl_present(px);
            if (!mute)
                hsdl_audio(audio, SAMPLES_PER_FRAME);
            hsdl_pace();
        }
#endif
        if ((f + 1) % 60 == 0)
        {
            const bb_stats_t *st = bb_stats();
            printf("frame %5d  cpu %.2f ms (max %.2f)  sound %.2f  render %.2f  peak %5d  pc %04x/%04x/%04x/%04x  "
                   "irq %u/%u/%u/%u  latch %u  tiles %u  events max %u\n",
                   f + 1, t_emu * 1000 / 60, t_emu_max * 1000, t_snd * 1000 / 60, t_render * 1000 / 60, peak,
                   st->main_pc, st->sub_pc, st->sound_pc, st->mcu_pc, st->main_irqs, st->sub_irqs, st->sound_irqs,
                   st->mcu_irqs, st->latch_writes, st->objects_drawn, st->max_events);
            t_emu = t_snd = t_render = t_emu_max = 0;
            peak = 0;
        }
    }
    if (wav)
    {
        wav_header(wav, total_samples);
        fclose(wav);
    }
    if (video)
        fclose(video);
    if (hash)
        fclose(hash);
    uint32_t wr, rd;
    bb_debug_mcu_regs(&wr, &rd);
    printf("MCU registers written %08x, read %08x (bit n: register n)\n", wr, rd);
    printf("sound writes: YM2203 data %u, YM3526 data %u (rhythm mode on: %u); events dropped %u\n", bb_snd_writes[0],
           bb_snd_writes[1], bb_snd_rhythm, bb_stats()->events_dropped);
#if HOST_SDL
    if (live)
        hsdl_quit();
#endif
#if BB_Z80_COUNT
    if (hist_cpu)
    {
        /* the 40 busiest addresses, then the busiest 32-byte ranges */
        uint32_t tot = 0;
        for (int i = 0; i < 65536; i++)
            tot += hist[i];
        printf("pchist: %u opcodes\n", tot);
        {
            /* the busiest single addresses */
            static uint32_t h2[65536];
            memcpy(h2, hist, sizeof(h2));
            for (int k = 0; k < 40; k++)
            {
                int best = 0;
                for (int i = 1; i < 65536; i++)
                    if (h2[i] > h2[best])
                        best = i;
                if (!h2[best])
                    break;
                printf("    %04x %u\n", best, h2[best]);
                h2[best] = 0;
            }
        }
        static uint32_t rng[2048];
        for (int i = 0; i < 65536; i++)
            rng[i >> 5] += hist[i];
        for (int k = 0; k < 24; k++)
        {
            int best = 0;
            for (int i = 1; i < 2048; i++)
                if (rng[i] > rng[best])
                    best = i;
            if (!rng[best])
                break;
            printf("  %04x-%04x %5.1f%%\n", best << 5, (best << 5) + 31, 100.0 * rng[best] / (tot ? tot : 1));
            rng[best] = 0;
        }
    }
#endif
    return 0;
}
