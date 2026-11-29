/*
 * Bubble Bobble: the picture, after MAME's taito/bublbobl_v.cpp
 * (screen_update_bublbobl; license BSD-3-Clause, Chris Moore, Nicola
 * Salmoria).
 *
 * There are no tilemaps: the 192 entries of the object RAM (dd00-dfff) each
 * draw a column of up to 32 rows of two 8x8 tiles, read from the "video
 * RAM" (c000-dcff), with the column's shape from the video PROM; the
 * backgrounds are drawn this way too, over pen 255. bb_render_begin walks
 * the objects once a picture, as MAME does, into a list of the tiles to
 * draw; each band of rows then draws, in the list's order, the tiles that
 * cross it. Pen 15 is transparent.
 *
 * The raster's line y (0-255) is MAME's bitmap line; the picture is lines
 * 16-239.
 *
 * Views (bb_set_view): the raster as it is; turned half round, which is
 * MAME's flip screen (the list is made flipped); upright, Tokio's raster
 * turned clockwise (MAME's ROT90), where a row of the view is a column of
 * the raster: the view's row r is the raster's column r, its column c the
 * picture's line 223 - c.
 */
#include "bb_internal.h"

#define MAX_TILES 2048

typedef struct
{
    int16_t x;     /* may be off the raster: -256..+255 */
    uint8_t y;     /* MAME's line, 0-255 */
    uint8_t attr;  /* bits 0-3 the colour, 4 flip x, 5 flip y */
    uint16_t code; /* 0-16383 */
} tile_t;

static tile_t BB_RAM_DATA tiles[MAX_TILES];
static int ntiles;
/* a bit per tile: all its pixels are pen 15, nothing to draw (the empty
 * parts of the background columns) */
#define NTILES_GFX 16384
static uint8_t BB_RAM_DATA blank[NTILES_GFX / 8];
static uint16_t BB_RAM_DATA colours[256];
static uint8_t video_on;
static bb_view_t view = BB_VIEW_RASTER;

void bb_set_view(bb_view_t v) { view = v; }
int bb_view_w(void) { return view == BB_VIEW_UPRIGHT ? BB_H : BB_W; }
int bb_view_h(void) { return view == BB_VIEW_UPRIGHT ? BB_W : BB_H; }

void bb_video_reset(void)
{
    ntiles = 0;
    video_on = 0;
}

/* once a set is loaded: which tiles are blank */
void bb_video_start(void)
{
    const uint32_t *gfx = (const uint32_t *)m.part[BB_P_TILES];
    const uint32_t n = m.part_size[BB_P_TILES] / 32 < NTILES_GFX ? m.part_size[BB_P_TILES] / 32 : NTILES_GFX;
    memset(blank, 0, sizeof(blank));
    for (uint32_t t = 0; t < n; t++)
    {
        uint32_t all = 0xffffffffu;
        for (int r = 0; r < 8; r++)
            all &= gfx[t * 8 + (uint32_t)r];
        if (all == 0xffffffffu)
            blank[t >> 3] |= (uint8_t)(1u << (t & 7));
    }
}

static inline uint16_t BB_HOT(rgb444_to_555)(uint8_t hi, uint8_t lo)
{
    const uint32_t r = hi >> 4, g = hi & 15, b = lo >> 4;
    return (uint16_t)((((r << 1) | (r >> 3)) << 10) | (((g << 1) | (g >> 3)) << 5) | ((b << 1) | (b >> 3)));
}

/* MAME's walk of the objects, into the list */
void BB_HOT(bb_render_begin)(void)
{
    BB_PROF_START(t0);
    for (int i = 0; i < 256; i++)
        colours[i] = rgb444_to_555(m.pal[2 * i], m.pal[2 * i + 1]);
    ntiles = 0;
    video_on = m.video_enable;
    if (!video_on || !(bb_video_mask & 1))
    {
        BB_PROF_ADD(6, t0);
        return;
    }
    const uint8_t *prom = m.part[BB_P_PROM];
    const uint8_t *obj = m.vram + 0x1d00;
    const int flip = m.flip ^ (view == BB_VIEW_TURNED);
    int sx = 0;
    for (int offs = 0; offs < 0x300; offs += 4)
    {
        if (!(obj[offs] | obj[offs + 1] | obj[offs + 2] | obj[offs + 3]))
            continue; /* an empty entry */
        const int gfx_num = obj[offs + 1], gfx_attr = obj[offs + 3];
        const uint8_t *prom_line = prom + 0x80 + ((gfx_num & 0xe0) >> 1);
        int gfx_offs = (gfx_num & 0x1f) * 0x80;
        if ((gfx_num & 0xa0) == 0xa0)
            gfx_offs |= 0x1000;
        const int sy = -obj[offs + 0];
        for (int yc = 0; yc < 32; yc++)
        {
            const uint8_t pl = prom_line[yc / 2];
            if (pl & 0x08)
                continue; /* NEXT */
            if (!(pl & 0x04))
            {
                /* a new column */
                sx = obj[offs + 2];
                if (gfx_attr & 0x40)
                    sx -= 256;
            }
            for (int xc = 0; xc < 2; xc++)
            {
                const int goffs = gfx_offs + xc * 0x40 + (yc & 7) * 0x02 + (pl & 0x03) * 0x10;
                const uint8_t a = m.vram[goffs + 1];
                int x = sx + xc * 8, y = (sy + yc * 8) & 0xff;
                int flipx = (a & 0x40) != 0, flipy = (a & 0x80) != 0;
                if (flip)
                {
                    x = 248 - x;
                    y = 248 - y;
                    flipx = !flipx;
                    flipy = !flipy;
                }
                const uint32_t code = (uint32_t)(m.vram[goffs] + 256 * (a & 0x03) + 1024 * (gfx_attr & 0x0f));
                if (x <= -8 || x >= BB_W || (blank[code >> 3] & (1u << (code & 7))))
                    continue;
                if (ntiles >= MAX_TILES)
                {
                    m.stats.tiles_dropped++;
                    continue;
                }
                tile_t *t = &tiles[ntiles++];
                t->x = (int16_t)x;
                t->y = (uint8_t)y;
                t->code = (uint16_t)code;
                t->attr = (uint8_t)(((a & 0x3c) >> 2) | (flipx << 4) | (flipy << 5));
            }
        }
        sx += 16;
    }
    m.stats.objects_drawn = (uint32_t)ntiles;
    BB_PROF_ADD(6, t0);
}

static void BB_HOT(render_raster)(uint16_t *dst, int pitch, int y0, int y1)
{
    const uint16_t bg = colours[255];
    for (int y = y0; y < y1; y++)
    {
        uint16_t *row = dst + (y - y0) * pitch;
        for (int x = 0; x < BB_W; x++)
            row[x] = bg;
    }
    if (!video_on)
        return;
    const uint32_t *gfx = (const uint32_t *)m.part[BB_P_TILES];
    /* the band's MAME lines */
    const int l0 = y0 + BB_PIC_TOP, l1 = y1 + BB_PIC_TOP;
    for (int i = 0; i < ntiles; i++)
    {
        const tile_t *t = &tiles[i];
        /* the tile's lines, wrapping at 256 as MAME's bitmap does not: a
         * tile at line 252 shows its top rows only */
        const int ty = t->y;
        if (ty + 8 <= l0 || ty >= l1)
            continue;
        const uint32_t *td = gfx + (uint32_t)t->code * 8;
        const uint16_t *pal = colours + ((t->attr & 15) << 4);
        const int flipx = (t->attr >> 4) & 1, flipy = (t->attr >> 5) & 1;
        const int r0 = l0 > ty ? l0 - ty : 0, r1 = l1 < ty + 8 ? l1 - ty : 8;
        for (int r = r0; r < r1; r++)
        {
            uint32_t bits = td[flipy ? 7 - r : r];
            if (bits == 0xffffffffu)
                continue; /* all transparent */
            uint16_t *out = dst + (ty + r - l0) * pitch;
            for (int px = 0; px < 8; px++)
            {
                const uint32_t pen = (bits >> (4 * (flipx ? 7 - px : px))) & 15;
                const int x = t->x + px;
                if (pen != 15 && x >= 0 && x < BB_W)
                    out[x] = pal[pen];
            }
        }
    }
}

/* The upright view: rows r0..r1-1 are the raster's columns r0..r1-1. */
static void BB_HOT(render_upright)(uint16_t *dst, int pitch, int r0, int r1)
{
    const uint16_t bg = colours[255];
    for (int r = r0; r < r1; r++)
    {
        uint16_t *row = dst + (r - r0) * pitch;
        for (int x = 0; x < BB_H; x++)
            row[x] = bg;
    }
    if (!video_on)
        return;
    const uint32_t *gfx = (const uint32_t *)m.part[BB_P_TILES];
    for (int i = 0; i < ntiles; i++)
    {
        const tile_t *t = &tiles[i];
        const int tx = t->x;
        if (tx + 8 <= r0 || tx >= r1)
            continue;
        /* the tile's lines in the picture (16-239), wrapping at 256 as in
         * the raster view */
        const int ty = t->y;
        const int l0 = ty < BB_PIC_TOP ? BB_PIC_TOP - ty : 0;
        const int l1 = ty + 8 > BB_PIC_TOP + BB_H ? BB_PIC_TOP + BB_H - ty : 8;
        if (l0 >= l1)
            continue;
        const uint32_t *td = gfx + (uint32_t)t->code * 8;
        const uint16_t *pal = colours + ((t->attr & 15) << 4);
        const int flipx = (t->attr >> 4) & 1, flipy = (t->attr >> 5) & 1;
        const int c0 = r0 > tx ? r0 - tx : 0, c1 = r1 < tx + 8 ? r1 - tx : 8;
        for (int c = c0; c < c1; c++)
        {
            /* the raster's column tx + c: the view's row */
            uint16_t *out = dst + (tx + c - r0) * pitch;
            const int shift = 4 * (flipx ? 7 - c : c);
            for (int l = l0; l < l1; l++)
            {
                const uint32_t pen = (td[flipy ? 7 - l : l] >> shift) & 15;
                if (pen != 15)
                    out[BB_H - 1 - (ty + l - BB_PIC_TOP)] = pal[pen];
            }
        }
    }
}

void BB_HOT(bb_render_rows)(uint16_t *dst, int pitch, int y0, int y1)
{
    BB_PROF_START(t0);
    if (view == BB_VIEW_UPRIGHT)
        render_upright(dst, pitch, y0, y1);
    else
        render_raster(dst, pitch, y0, y1);
    BB_PROF_ADD(4, t0);
}
