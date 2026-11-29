/*
 * The ROM sets, from MAME's taito/bublbobl.cpp (license BSD-3-Clause, Chris
 * Moore, Nicola Salmoria). The files are found by size and CRC32
 * (romload.c), so their names are only for messages.
 *
 * Bubble Bobble: MAME's bublbobl (Japan, Ver 0.1) and its clones bublbobl1
 * (Japan, Ver 0.0), bublboblr (US, Ver 5.1) and bublboblr1 (US, Ver 1.0), in
 * that order of preference: they differ in the main CPU's program only.
 * Tokio: MAME's tokio (newer) and its clones tokioo (older) and tokiou (US).
 * The bootlegs, which run without the microcontroller, are not offered.
 *
 * A file that versions share is listed once, for all of them: the loader
 * matches by CRC and would otherwise find the same file twice. MAME's merged
 * zips hold every version (the clones in subfolders); a split or non-merged
 * set holds one.
 *
 * The DIP switches start at MAME's defaults. A menu offers the coinage and
 * the game's own switches, but not the test modes or the flipped picture.
 */
#include "bb.h"

#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

#define V0 0x001
#define V1 0x002
#define V2 0x004
#define V3 0x008

/* MAME's ROM_START blocks. */
static const bb_romfile_t files_bublbobl[] = {
    {"a78-06-1.51", 0x567934b6, 0x08000, BB_R_MAIN, 0x00000, V0},
    {"a78-05-1.52", 0x9f8ee242, 0x10000, BB_R_MAIN, 0x10000, V0},
    {"a78-06.51", 0x32c8305b, 0x08000, BB_R_MAIN, 0x00000, V1 | V3},
    {"a78-05.52", 0x53f4bc6e, 0x10000, BB_R_MAIN, 0x10000, V1},
    {"a78-25.51", 0x2d901c9d, 0x08000, BB_R_MAIN, 0x00000, V2},
    {"a78-24.52", 0xb7afedc4, 0x10000, BB_R_MAIN, 0x10000, V2},
    {"a78-21.52", 0x2844033d, 0x10000, BB_R_MAIN, 0x10000, V3},
    {"a78-08.37", 0xae11a07b, 0x08000, BB_R_SUB, 0x00000, 0},
    {"a78-07.46", 0x4f9a26e8, 0x08000, BB_R_SOUND, 0x00000, 0},
    {"a78-01.17", 0xb1bfb53d, 0x01000, BB_R_MCU, 0x00000, 0},
    {"a78-09.12", 0x20358c22, 0x08000, BB_R_GFX, 0x00000, 0},
    {"a78-10.13", 0x930168a9, 0x08000, BB_R_GFX, 0x08000, 0},
    {"a78-11.14", 0x9773e512, 0x08000, BB_R_GFX, 0x10000, 0},
    {"a78-12.15", 0xd045549b, 0x08000, BB_R_GFX, 0x18000, 0},
    {"a78-13.16", 0xd0af35c5, 0x08000, BB_R_GFX, 0x20000, 0},
    {"a78-14.17", 0x7b5369a8, 0x08000, BB_R_GFX, 0x28000, 0},
    {"a78-15.30", 0x6b61a413, 0x08000, BB_R_GFX, 0x40000, 0},
    {"a78-16.31", 0xb5492d97, 0x08000, BB_R_GFX, 0x48000, 0},
    {"a78-17.32", 0xd69762d5, 0x08000, BB_R_GFX, 0x50000, 0},
    {"a78-18.33", 0x9f243b68, 0x08000, BB_R_GFX, 0x58000, 0},
    {"a78-19.34", 0x66e9438c, 0x08000, BB_R_GFX, 0x60000, 0},
    {"a78-20.35", 0x9ef863ad, 0x08000, BB_R_GFX, 0x68000, 0},
    {"a71-25.41", 0x2d0f8545, 0x00100, BB_R_PROM, 0x00000, 0},
}; /* 23 files */

static const bb_romfile_t files_tokio[] = {
    {"a71-02-1.ic4", 0xbb8dabd7, 0x8000, BB_R_MAIN, 0x00000, V0},
    {"a71-03-1.ic5", 0xee49b383, 0x8000, BB_R_MAIN, 0x10000, V0},
    {"a71-06-1.ic8", 0x56927b3f, 0x8000, BB_R_MAIN, 0x28000, V0 | V2},
    {"a71-02.ic4", 0xd556c908, 0x8000, BB_R_MAIN, 0x00000, V1},
    {"a71-03.ic5", 0x69dacf44, 0x8000, BB_R_MAIN, 0x10000, V1},
    {"a71-06.ic8", 0x447d6779, 0x8000, BB_R_MAIN, 0x28000, V1},
    {"a71-27-1.ic4", 0x8c180896, 0x8000, BB_R_MAIN, 0x00000, V2},
    {"a71-28-1.ic5", 0x1b447527, 0x8000, BB_R_MAIN, 0x10000, V2},
    {"a71-04.ic6", 0xa0a4ce0e, 0x8000, BB_R_MAIN, 0x18000, 0},
    {"a71-05.ic7", 0x6da0b945, 0x8000, BB_R_MAIN, 0x20000, 0},
    {"a71-01.ic1", 0x0867c707, 0x8000, BB_R_SUB, 0x00000, 0},
    {"a71-07.ic10", 0xf298cc7b, 0x8000, BB_R_SOUND, 0x00000, 0},
    {"a71__24.ic57", 0x0f4b25de, 0x0800, BB_R_MCU, 0x00000, 0},
    {"a71-08.ic12", 0x0439ab13, 0x8000, BB_R_GFX, 0x00000, 0},
    {"a71-09.ic13", 0xedb3d2ff, 0x8000, BB_R_GFX, 0x08000, 0},
    {"a71-10.ic14", 0x69f0888c, 0x8000, BB_R_GFX, 0x10000, 0},
    {"a71-11.ic15", 0x4ae07c31, 0x8000, BB_R_GFX, 0x18000, 0},
    {"a71-12.ic16", 0x3f6bd706, 0x8000, BB_R_GFX, 0x20000, 0},
    {"a71-13.ic17", 0xf2c92aaa, 0x8000, BB_R_GFX, 0x28000, 0},
    {"a71-14.ic18", 0xc574b7b2, 0x8000, BB_R_GFX, 0x30000, 0},
    {"a71-15.ic19", 0x12d87e7f, 0x8000, BB_R_GFX, 0x38000, 0},
    {"a71-16.ic30", 0x0bce35b6, 0x8000, BB_R_GFX, 0x40000, 0},
    {"a71-17.ic31", 0xdeda6387, 0x8000, BB_R_GFX, 0x48000, 0},
    {"a71-18.ic32", 0x330cd9d7, 0x8000, BB_R_GFX, 0x50000, 0},
    {"a71-19.ic33", 0xfc4b29e0, 0x8000, BB_R_GFX, 0x58000, 0},
    {"a71-20.ic34", 0x65acb265, 0x8000, BB_R_GFX, 0x60000, 0},
    {"a71-21.ic35", 0x33cde9b2, 0x8000, BB_R_GFX, 0x68000, 0},
    {"a71-22.ic36", 0xfb98eac0, 0x8000, BB_R_GFX, 0x70000, 0},
    {"a71-23.ic37", 0x30bd46ad, 0x8000, BB_R_GFX, 0x78000, 0},
    {"a71-25.ic41", 0x2d0f8545, 0x0100, BB_R_PROM, 0x00000, 0},
}; /* 30 files */

#define DIP_HELP(text) text ". Saving restarts game"
#define DIP(label, text, port, mask, names, values) {label, DIP_HELP(text), port, mask, N(values), names, values}

static const char *const coin_names[] = {"2 coins, 1 credit", "1 coin, 1 credit", "2 coins, 3 credits", "1 coin, 2 credits"};
static const uint8_t coin_a_values[] = {0x10, 0x30, 0x00, 0x20};
static const uint8_t coin_b_values[] = {0x40, 0xc0, 0x00, 0x80};
static const char *const off_on_names[] = {"Off", "On"};
static const uint8_t demo_values[] = {0x00, 0x08};

/* Bubble Bobble: "Mode" is offered as the language of the game (its test
 * modes are not) */
static const char *const bb_language_names[] = {"English", "Japanese"};
static const uint8_t bb_language_values[] = {0x04, 0x05};
static const char *const bb_difficulty_names[] = {"Easy", "Normal", "Hard", "Very hard"};
static const uint8_t bb_difficulty_values[] = {0x02, 0x03, 0x01, 0x00};
static const char *const bb_bonus_names[] = {"20K 80K 300K", "30K 100K 400K", "40K 200K 500K", "50K 250K 500K"};
static const uint8_t bb_bonus_values[] = {0x08, 0x0c, 0x04, 0x00};
static const char *const bb_lives_names[] = {"1", "2", "3", "5"};
static const uint8_t bb_lives_values[] = {0x10, 0x00, 0x30, 0x20};

static const bb_dip_t dips_bublbobl[] = {
    DIP("Language", "Text of the game", BB_DIP_DSW0, 0x05, bb_language_names, bb_language_values),
    DIP("Coin A", "Coin slot 1", BB_DIP_DSW0, 0x30, coin_names, coin_a_values),
    DIP("Coin B", "Coin slot 2", BB_DIP_DSW0, 0xc0, coin_names, coin_b_values),
    DIP("Demo sounds", "Sound in attract", BB_DIP_DSW0, 0x08, off_on_names, demo_values),
    DIP("Difficulty", "Game difficulty", BB_DIP_DSW1, 0x03, bb_difficulty_names, bb_difficulty_values),
    DIP("Bonus life", "Extra lives at", BB_DIP_DSW1, 0x0c, bb_bonus_names, bb_bonus_values),
    DIP("Lives", "Lives at start", BB_DIP_DSW1, 0x30, bb_lives_names, bb_lives_values),
};

static const char *const tk_easy_hard_names[] = {"Few (easy)", "Many (hard)"};
static const uint8_t tk_enemies_values[] = {0x01, 0x00};
static const uint8_t tk_shots_values[] = {0x02, 0x00};
static const char *const tk_bonus_names[] = {"100K 400K", "200K 400K", "300K 400K", "400K 400K"};
static const uint8_t tk_bonus_values[] = {0x0c, 0x08, 0x04, 0x00};
static const char *const tk_lives_names[] = {"3", "4", "5", "6"};
static const uint8_t tk_lives_values[] = {0x30, 0x20, 0x10, 0x00};
static const char *const tk_language_names[] = {"English", "Japanese"};
static const uint8_t tk_language_values[] = {0x00, 0x80};

static const bb_dip_t dips_tokio[] = {
    DIP("Coin A", "Coin slot 1", BB_DIP_DSW0, 0x30, coin_names, coin_a_values),
    DIP("Coin B", "Coin slot 2", BB_DIP_DSW0, 0xc0, coin_names, coin_b_values),
    DIP("Demo sounds", "Sound in attract", BB_DIP_DSW0, 0x08, off_on_names, demo_values),
    DIP("Enemies", "How many enemies", BB_DIP_DSW1, 0x01, tk_easy_hard_names, tk_enemies_values),
    DIP("Enemy shots", "How many shots", BB_DIP_DSW1, 0x02, tk_easy_hard_names, tk_shots_values),
    DIP("Bonus life", "Extra lives at", BB_DIP_DSW1, 0x0c, tk_bonus_names, tk_bonus_values),
    DIP("Lives", "Lives at start", BB_DIP_DSW1, 0x30, tk_lives_names, tk_lives_values),
    DIP("Language", "Text of the game", BB_DIP_DSW1, 0x80, tk_language_names, tk_language_values),
};

const bb_set_info_t bb_sets[BB_SET_COUNT] = {
    [BB_SET_BUBLBOBL] =
        {
            .title = "Bubble Bobble",
            .folder = "BUBLBOBL",
            .mameset = "bublbobl",
            .variant_set = {"bublbobl", "bublbobl1", "bublboblr", "bublboblr1"},
            .variant_name = {"Japan, Ver 0.1", "Japan, Ver 0.0", "US, Ver 5.1", "US, Ver 1.0"},
            .nvariants = 4,
            .files = files_bublbobl,
            .nfiles = N(files_bublbobl),
            .region_size =
                {
                    [BB_R_MAIN] = 0x30000,
                    [BB_R_SUB] = 0x8000,
                    [BB_R_SOUND] = 0x8000,
                    [BB_R_MCU] = 0x1000,
                    [BB_R_GFX] = 0x80000,
                    [BB_R_PROM] = 0x100,
                },
            .dips = dips_bublbobl,
            .ndips = N(dips_bublbobl),
            /* DSW0: game in English, not flipped, demo sounds, 1 coin 1
             * credit; DSW1: normal, 30K 100K 400K, 3 lives, the unknown
             * switch off, the 512 kb ROM type (every set here) */
            .dsw = {0xfe, 0xff},
            .vertical = 0,
        },
    [BB_SET_TOKIO] =
        {
            .title = "Tokio",
            .folder = "TOKIO",
            .mameset = "tokio",
            .variant_set = {"tokio", "tokioo", "tokiou"},
            .variant_name = {"newer", "older", "US"},
            .nvariants = 3,
            .files = files_tokio,
            .nfiles = N(files_tokio),
            .region_size =
                {
                    [BB_R_MAIN] = 0x30000,
                    [BB_R_SUB] = 0x8000,
                    [BB_R_SOUND] = 0x8000,
                    [BB_R_MCU] = 0x800,
                    [BB_R_GFX] = 0x80000,
                    [BB_R_PROM] = 0x100,
                },
            .dips = dips_tokio,
            .ndips = N(dips_tokio),
            /* DSW0: upright, not flipped, not in service mode, demo sounds,
             * 1 coin 1 credit; DSW1: many enemies, few shots, 100K 400K, 3
             * lives, English */
            .dsw = {0xfe, 0x7e},
            .vertical = 1,
        },
};

const bb_dip_t *bb_variant_dips(bb_set_id_t set, int variant, int *count)
{
    (void)variant;
    *count = bb_sets[set].ndips;
    return bb_sets[set].dips;
}

void bb_dip_defaults(bb_set_id_t set, int variant, uint8_t *ports)
{
    (void)variant;
    for (int p = 0; p < BB_DIP_PORTS; p++)
        ports[p] = bb_sets[set].dsw[p];
}

int bb_dip_choice(const bb_dip_t *d, const uint8_t *ports)
{
    for (int c = 0; c < d->count; c++)
        if ((ports[d->port] & d->mask) == d->values[c])
            return c;
    return -1;
}

void bb_dip_select(const bb_dip_t *d, uint8_t *ports, int choice)
{
    ports[d->port] = (uint8_t)((ports[d->port] & ~d->mask) | d->values[choice]);
}

bb_files_t bb_variant_files(bb_set_id_t set, int v)
{
    const bb_set_info_t *s = &bb_sets[set];
    bb_files_t m = 0;
    for (int i = 0; i < s->nfiles; i++)
        if (!s->files[i].variants || (s->files[i].variants & (1u << v)))
            m |= (bb_files_t)1 << i;
    return m;
}

int bb_variant_found(bb_set_id_t set, bb_files_t found)
{
    for (int v = 0; v < bb_sets[set].nvariants; v++)
    {
        const bb_files_t need = bb_variant_files(set, v);
        if ((found & need) == need)
            return v;
    }
    return -1;
}

int bb_variant_nearest(bb_set_id_t set, bb_files_t found)
{
    int best = 0, best_missing = 1000;
    for (int v = 0; v < bb_sets[set].nvariants; v++)
    {
        const bb_files_t missing = bb_variant_files(set, v) & ~found;
        const int n = __builtin_popcountll(missing);
        if (n < best_missing)
        {
            best_missing = n;
            best = v;
        }
    }
    return best;
}
