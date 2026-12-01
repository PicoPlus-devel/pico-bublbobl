/*
 * Loading a set: its files into what the machine runs from, after MAME's
 * taito/bublbobl.cpp (license BSD-3-Clause, Chris Moore, Nicola Salmoria):
 * the ROM regions and gfx_bublbobl's charlayout.
 *
 * The programs, the microcontroller's ROM and the PROM are used as MAME
 * loads them. The tiles are decoded once: the region (inverted, MAME's
 * ROMREGION_INVERT) holds two bit planes in each half, a tile's 8 rows of 16
 * bits each; they become 8 rows of 32 bits, pixel x in bits 4x..4x+3, its
 * pen MSB first as MAME's planes (0, 4, half, half + 4).
 *
 * From pico-robocop2's r2_load.c.
 */
#include <string.h>

#include "bb.h"

bb_files_t bb_load_files(bb_set_id_t set, bb_files_t want, const bb_io_t *io, const char *dir,
                         uint8_t *(*dest)(void *arg, int i), void *arg);

typedef struct
{
    const bb_set_info_t *s;
    uint8_t *region[BB_R_COUNT];
} load_ctx_t;

/* where file i goes: its region and offset, or NULL (not loaded now) */
static uint8_t *dest(void *arg, int i)
{
    load_ctx_t *c = (load_ctx_t *)arg;
    const bb_romfile_t *f = &c->s->files[i];
    uint8_t *r = c->region[f->region];
    if (!r || f->offset + f->size > c->s->region_size[f->region])
        return NULL;
    return r + f->offset;
}

static bb_files_t files_of(const bb_set_info_t *s, bb_files_t want, uint32_t regions)
{
    bb_files_t m = 0;
    for (int i = 0; i < s->nfiles; i++)
        if ((want & ((bb_files_t)1 << i)) && (regions & (1u << s->files[i].region)))
            m |= (bb_files_t)1 << i;
    return m;
}

/* MAME's charlayout: 8x8, RGN_FRAC(1,2) tiles, planes {0, 4, half, half+4},
 * x {3,2,1,0, 11,10,9,8}, rows 16 bits apart, 128 bits a tile; the region
 * is inverted. */
static void convert_tiles(const uint8_t *raw, uint32_t size, uint32_t *out)
{
    const uint32_t half = size / 2, ntiles = half / 16;
    static const uint8_t xbit[8] = {3, 2, 1, 0, 11, 10, 9, 8};
    for (uint32_t t = 0; t < ntiles; t++)
        for (int y = 0; y < 8; y++)
        {
            uint32_t word = 0;
            const uint32_t row = t * 128 + (uint32_t)y * 16; /* bit offset of the row */
            for (int x = 0; x < 8; x++)
            {
                uint32_t pen = 0;
                static const uint32_t plane_bit[4] = {0, 4, 0, 4};
                for (int p = 0; p < 4; p++)
                {
                    const uint32_t bit = row + plane_bit[p] + xbit[x];
                    const uint8_t byte = (uint8_t)~raw[(p >= 2 ? half : 0) + (bit >> 3)];
                    pen |= (uint32_t)((byte >> (7 - (bit & 7))) & 1) << (3 - p);
                }
                word |= pen << (4 * x);
            }
            out[t * 8 + (uint32_t)y] = word;
        }
}

bb_files_t bb_load(bb_set_id_t set, int v, const bb_io_t *io, const char *dir, void *(*alloc)(uint32_t),
                   void (*free_fn)(void *), const uint8_t **parts, uint32_t *part_sizes)
{
    const bb_set_info_t *s = &bb_sets[set];
    load_ctx_t c;
    uint8_t *out[BB_P_COUNT];
    uint32_t out_size[BB_P_COUNT];
    uint8_t *raw = NULL;
    for (int p = 0; p < BB_P_COUNT; p++)
    {
        out[p] = NULL;
        parts[p] = NULL;
        part_sizes[p] = 0;
    }
    out_size[BB_P_MAIN] = s->region_size[BB_R_MAIN];
    out_size[BB_P_SUB] = s->region_size[BB_R_SUB];
    out_size[BB_P_SOUND] = s->region_size[BB_R_SOUND];
    out_size[BB_P_MCU] = s->region_size[BB_R_MCU];
    out_size[BB_P_TILES] = s->region_size[BB_R_GFX]; /* 32 bytes a tile either way */
    out_size[BB_P_PROM] = s->region_size[BB_R_PROM];
    const bb_files_t want = bb_variant_files(set, v);
    bb_files_t got = 0;

    /* the tiles first, the largest: loaded, converted, the load freed */
    out[BB_P_TILES] = (uint8_t *)alloc(out_size[BB_P_TILES]);
    raw = (uint8_t *)alloc(s->region_size[BB_R_GFX]);
    if (!out[BB_P_TILES] || !raw)
        goto fail;
    memset(raw, 0, s->region_size[BB_R_GFX]); /* the empty parts: pen 15 once inverted */
    memset(&c, 0, sizeof(c));
    c.s = s;
    c.region[BB_R_GFX] = raw;
    {
        const bb_files_t w = files_of(s, want, 1u << BB_R_GFX);
        const bb_files_t g = bb_load_files(set, w, io, dir, dest, &c);
        got |= g;
        if (g != w)
            goto out;
    }
    convert_tiles(raw, s->region_size[BB_R_GFX], (uint32_t *)out[BB_P_TILES]);
    free_fn(raw);
    raw = NULL;

    /* the rest as it is */
    static const struct
    {
        uint8_t region, part;
    } plain[] = {{BB_R_MAIN, BB_P_MAIN},   {BB_R_SUB, BB_P_SUB},   {BB_R_SOUND, BB_P_SOUND},
                 {BB_R_MCU, BB_P_MCU},     {BB_R_PROM, BB_P_PROM}};
    memset(&c, 0, sizeof(c));
    c.s = s;
    uint32_t regions = 0;
    for (unsigned k = 0; k < sizeof(plain) / sizeof(plain[0]); k++)
    {
        const int p = plain[k].part;
        out[p] = (uint8_t *)alloc(out_size[p]);
        if (!out[p])
            goto fail;
        memset(out[p], 0, out_size[p]); /* MAME's regions are 00 where no file is loaded */
        c.region[plain[k].region] = out[p];
        regions |= 1u << plain[k].region;
    }
    {
        const bb_files_t w = files_of(s, want, regions);
        const bb_files_t g = bb_load_files(set, w, io, dir, dest, &c);
        got |= g;
        if (g != w)
            goto out;
    }
    for (int p = 0; p < BB_P_COUNT; p++)
    {
        parts[p] = out[p];
        part_sizes[p] = out_size[p];
    }
    return got;

fail:
    got = 0;
out:
    if (raw)
        free_fn(raw);
    for (int p = 0; p < BB_P_COUNT; p++)
        if (out[p])
            free_fn(out[p]);
    return got;
}

/* ---------------------------------------------------------------------------
 * A window of a part at a time (the flash store, pico_shared's
 * flashstore_core.h), the same bytes as bb_load's: the regions are zero where
 * no file is; tile t (32 bytes) comes from bytes 16t..16t+15 of each half of
 * the graphics region, put after the window as [first half][second half] for
 * convert_tiles.
 * ------------------------------------------------------------------------ */
void bb_part_sizes(bb_set_id_t set, int v, uint32_t *sizes)
{
    (void)v;
    const bb_set_info_t *s = &bb_sets[set];
    for (int p = 0; p < BB_P_COUNT; p++)
        sizes[p] = 0;
    sizes[BB_P_MAIN] = s->region_size[BB_R_MAIN];
    sizes[BB_P_SUB] = s->region_size[BB_R_SUB];
    sizes[BB_P_SOUND] = s->region_size[BB_R_SOUND];
    sizes[BB_P_MCU] = s->region_size[BB_R_MCU];
    sizes[BB_P_TILES] = s->region_size[BB_R_GFX];
    sizes[BB_P_PROM] = s->region_size[BB_R_PROM];
}

typedef struct
{
    const bb_set_info_t *s;
    bb_files_t want;
} files_ctx_t;

/* file i: its region (the key), in one run from its offset */
static int file_runs(void *ctx, int i, uint32_t *size, uint32_t *crc, fs_run_t *runs)
{
    const files_ctx_t *c = (const files_ctx_t *)ctx;
    if (!(c->want >> i & 1))
        return 0;
    const bb_romfile_t *f = &c->s->files[i];
    *size = f->size;
    *crc = f->crc;
    runs[0] = (fs_run_t){f->region, 0, f->size, f->offset};
    return 1;
}

int bb_load_window(bb_set_id_t set, int v, const fs_reader_t *rd, const fs_locs_t *locs, fs_stream_t *st,
                   const uint8_t *extra, int part, uint32_t ofs, uint32_t size, uint8_t *buf)
{
    (void)extra;
    const bb_set_info_t *s = &bb_sets[set];
    uint32_t sizes[BB_P_COUNT];
    bb_part_sizes(set, v, sizes);
    if (part < 0 || part >= BB_P_COUNT || !size || ofs + size > sizes[part])
        return 0;
    static const uint8_t region_of[BB_P_COUNT] = {
        [BB_P_MAIN] = BB_R_MAIN, [BB_P_SUB] = BB_R_SUB, [BB_P_SOUND] = BB_R_SOUND,
        [BB_P_MCU] = BB_R_MCU,   [BB_P_TILES] = BB_R_GFX, [BB_P_PROM] = BB_R_PROM,
    };
    fs_window_t w;
    memset(&w, 0, sizeof(w));
    uint8_t *raw = NULL;
    if (part == BB_P_TILES)
    {
        if ((ofs | size) & 31)
            return 0;
        const uint32_t half = s->region_size[BB_R_GFX] / 2, n = size / 2;
        raw = buf + size;
        memset(raw, 0, size); /* the empty parts: pen 15 once inverted */
        w.want[0] = (fs_want_t){BB_R_GFX, ofs / 2, ofs / 2 + n, raw, 1, 0};
        w.want[1] = (fs_want_t){BB_R_GFX, half + ofs / 2, half + ofs / 2 + n, raw + n, 1, 0};
        w.nwant = 2;
    }
    else
    {
        memset(buf, 0, size); /* MAME's regions are 00 where no file is loaded */
        w.want[0] = (fs_want_t){region_of[part], ofs, ofs + size, buf, 1, 0};
        w.nwant = 1;
    }
    files_ctx_t c = {s, bb_variant_files(set, v)};
    w.file = file_runs;
    w.ctx = &c;
    w.nfiles = s->nfiles;
    if (!fs_window_fill(&w, rd, locs, st))
        return 0;
    if (raw)
        convert_tiles(raw, size, (uint32_t *)buf);
    return 1;
}
