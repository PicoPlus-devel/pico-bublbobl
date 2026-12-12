/*
 * The controllers onto the cabinet; see bb_input.h. From pico-robocop2's
 * r2_input.c (after pico-salamander's sal_input.c and pico-1943's
 * c1943_input.c).
 */
#include "bb_input.h"

#include "bb.h"

/* A coin switch is a pulse: held this many frames. */
#define COIN_FRAMES 6

void bb_pads_reset(bb_pads_t *s)
{
    s->prev = s->prev2 = ~0u;
    s->select_used = s->select2_used = 1;
    s->coin = s->coin2 = 0;
    s->wait_release = 1;
}

uint32_t bb_pads_roles(uint32_t pad, int snes_layout)
{
    if (snes_layout)
        return pad;
    uint32_t r = pad & ~(uint32_t)(BB_PAD_A | BB_PAD_B | BB_PAD_Y);
    if (pad & BB_PAD_B)
        r |= BB_PAD_Y;
    if (pad & BB_PAD_A)
        r |= BB_PAD_B;
    if (pad & BB_PAD_Y)
        r |= BB_PAD_A;
    return r;
}

/* One player's buttons by role (bb_pads_roles()) to the cabinet's: button 1
 * (blow a bubble, Tokio's shot) on Y and A, button 2 (jump, Tokio's bomb) on
 * B and X. */
static uint32_t player(uint32_t pad, int rapid, int rapid_phase)
{
    uint32_t in = 0;
    if (pad & BB_PAD_RIGHT)
        in |= BB_IN_RIGHT;
    if (pad & BB_PAD_LEFT)
        in |= BB_IN_LEFT;
    if (pad & BB_PAD_DOWN)
        in |= BB_IN_DOWN;
    if (pad & BB_PAD_UP)
        in |= BB_IN_UP;
    if (((pad & BB_PAD_Y) && (!rapid || rapid_phase)) || (pad & BB_PAD_A))
        in |= BB_IN_B1;
    if (pad & (BB_PAD_B | BB_PAD_X))
        in |= BB_IN_B2;
    return in;
}

uint32_t bb_pads_map(bb_pads_t *s, uint32_t p1, uint32_t p2, uint32_t g1, uint32_t g2, int rapid, int *settings,
                     int *fps)
{
    const uint32_t combo = BB_PAD_SELECT | BB_PAD_START;
    const uint32_t pushed = p1 & ~s->prev;
    s->frame++;
    *settings = (p1 & combo) == combo && (s->prev & combo) != combo;
    *fps = (p1 & BB_PAD_START) && (pushed & BB_PAD_A);

    if (p1 & BB_PAD_SELECT)
    {
        if (p1 & ~(uint32_t)BB_PAD_SELECT)
            s->select_used = 1;
    }
    else if (s->prev & BB_PAD_SELECT)
    {
        if (!s->select_used)
            s->coin = COIN_FRAMES;
        s->select_used = 0;
    }
    if (pushed & BB_PAD_COIN)
        s->coin = COIN_FRAMES;
    /* the second controller's SELECT: a coin in the second slot */
    if (p2 & BB_PAD_SELECT)
    {
        if (p2 & ~(uint32_t)BB_PAD_SELECT)
            s->select2_used = 1;
    }
    else if (s->prev2 & BB_PAD_SELECT)
    {
        if (!s->select2_used)
            s->coin2 = COIN_FRAMES;
        s->select2_used = 0;
    }
    s->prev = p1;
    s->prev2 = p2;

    if (s->wait_release)
    {
        s->wait_release = (p1 | p2) != 0;
        s->coin = s->coin2 = 0;
        return 0;
    }

    uint32_t in = 0;
    if (s->coin > 0)
    {
        s->coin--;
        in |= BB_IN_COIN1;
    }
    if (s->coin2 > 0)
    {
        s->coin2--;
        in |= BB_IN_COIN2;
    }
    if (p1 & BB_PAD_SELECT)
        return in; /* a modifier combination, not game input */
    if (p2 & BB_PAD_SELECT)
        p2 = g2 = 0; /* the same on the second controller */

    const int rapid_phase = (s->frame & 4) != 0;
    if ((p1 & BB_PAD_START) && !(p1 & BB_PAD_A))
        in |= BB_IN_START1;
    if ((p2 & BB_PAD_START) || (p1 & BB_PAD_START2))
        in |= BB_IN_START2;
    /* while START is held, A toggles the frame rate: the face buttons, which
     * may play A on another role, do not play */
    if (p1 & BB_PAD_START)
        g1 &= ~(uint32_t)(BB_PAD_A | BB_PAD_B | BB_PAD_X | BB_PAD_Y);
    in |= player(g1, rapid, rapid_phase);
    in |= BB_IN_P2(player(g2, rapid, rapid_phase));
    return in;
}
