/**
 * @file saver_hourglass_core.c
 * @ingroup saver_hourglass_core
 * @brief An hourglass of falling sand: a falling sand automaton in a glass of two bulbs, turned over when drained.
 */
#include "saver_hourglass_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *hg_cell;                  /**< the cells, HG_N per row */
static uint16_t *hg_chg;                  /**< the cells changed since hourglass_changes_clear() (each once) */
static uint8_t *hg_dirty;                 /**< each cell: listed in hg_chg */
static int hg_nchg;                       /**< how many */
static int hg_count;                      /**< the grains */
static int hg_up;                         /**< the grains above the neck's row */
static uint32_t hg_rng = 1;               /**< the random numbers' state (xorshift32, never 0) */

/** @brief A cell a grain left this step: empty, but no grain goes in until the next step. A gap then climbs up
 *         through packed sand a row a step, as it does in real sand (else a whole packed column falls at once,
 *         and the grains beside it never slide in). */
#define VACATED 0xFE

/**
 * @brief A random number.
 * @return 32 random bits
 */
static uint32_t rnd(void)
{
    uint32_t x = hg_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return hg_rng = x;
}

/**
 * @brief A cell listed as changed (once).
 * @param[in] i  y * HG_N + x
 */
static void changed(int i)
{
    if (!hg_dirty[i]) {
        hg_dirty[i] = 1;
        hg_chg[hg_nchg++] = (uint16_t)i;
    }
}

/* (documented in saver_hourglass_core.h) */
int hourglass_half_width(int y)
{
    if (y < HG_TOP || y > HG_BOTTOM) {
        return -1;
    }
    double t = fabs((double)(y - HG_MID)) / HG_RISE;   /* (smoothstep: its steepest, 1.5 / HG_RISE a row, keeps the
                                                           walls at 45 degrees or steeper) */
    t = t > 1 ? 1 : t;
    return HG_NECK_W + (int)lround((HG_BULB_W - HG_NECK_W) * t * t * (3 - 2 * t));
}

/* (documented in saver_hourglass_core.h) */
bool hourglass_start(uint32_t seed)
{
    if (!hg_cell) {
        hg_cell = malloc(HG_N * HG_N);
        hg_chg = malloc(HG_N * HG_N * sizeof(*hg_chg));
        hg_dirty = calloc(HG_N * HG_N, 1);
    }
    if (!hg_cell || !hg_chg || !hg_dirty) {
        hourglass_free();
        return false;
    }
    hg_rng = seed * 2654435761u + 0x9E3779B9u;
    if (!hg_rng) {
        hg_rng = 1;
    }
    for (int k = 0; k < 8; k++) {                   /* (mixed in: nearby seeds part at once) */
        rnd();
    }
    int bulb = 0;                                   /* the top bulb's cells */
    for (int y = 0; y < HG_N; y++) {
        const int w = hourglass_half_width(y);
        for (int x = 0; x < HG_N; x++) {
            hg_cell[y * HG_N + x] = w >= 0 && abs(x - HG_N / 2) <= w ? HG_EMPTY : HG_GLASS;
        }
        bulb += y < HG_MID && w >= 0 ? 2 * w + 1 : 0;
    }
    int top = HG_MID, n = 0;                        /* rows filled from the neck up, to HG_FILL % of the bulb */
    while (top > HG_TOP && n * 100 < bulb * HG_FILL) {
        top--;
        n += 2 * hourglass_half_width(top) + 1;
    }
    for (int y = top; y < HG_MID; y++) {
        const int band = (y - top) * HG_BANDS / (HG_MID - top);
        for (int x = 0; x < HG_N; x++) {
            if (hg_cell[y * HG_N + x] == HG_EMPTY) {
                hg_cell[y * HG_N + x] = (uint8_t)(1 + band * HG_SHADES + (int)(rnd() % HG_SHADES));
            }
        }
    }
    hg_count = hg_up = n;
    hourglass_changes_clear();
    hg_nchg = 0;
    return true;
}

/* (documented in saver_hourglass_core.h) */
void hourglass_free(void)
{
    free(hg_cell);
    free(hg_chg);
    free(hg_dirty);
    hg_cell = NULL;
    hg_chg = NULL;
    hg_dirty = NULL;
    hg_nchg = hg_count = hg_up = 0;
}

/**
 * @brief A grain moved to a cell in the row below.
 * @param[in] from  its cell, y * HG_N + x
 * @param[in] to  the cell it goes to
 */
static void move(int from, int to)
{
    hg_cell[to] = hg_cell[from];
    hg_cell[from] = VACATED;
    changed(from);
    changed(to);
    if (from < HG_MID * HG_N && to >= HG_MID * HG_N) {
        hg_up--;
    }
}

/* (documented in saver_hourglass_core.h) */
int hourglass_step(void)
{
    if (!hg_cell) {
        return 0;
    }
    int moved = 0;
    const int x0 = HG_N / 2 - HG_BULB_W, x1 = HG_N / 2 + HG_BULB_W;
    for (int y = HG_BOTTOM - 1; y >= HG_TOP; y--) { /* (from the bottom up: a grain moves once a step) */
        uint8_t *row = hg_cell + y * HG_N, *below = row + HG_N;
        const bool rtl = rnd() & 1;                 /* (each row's direction at random: no drift to a side) */
        uint32_t bits = 0;
        int nbits = 0;
        for (int i = x0; i <= x1; i++) {
            const int x = rtl ? x0 + x1 - i : i;
            const uint8_t c = row[x];
            if (c == HG_EMPTY || c == HG_GLASS) {
                continue;
            }
            if (below[x] == HG_EMPTY) {   /* (not VACATED: see it) */
                move(y * HG_N + x, (y + 1) * HG_N + x);
                moved++;
                continue;
            }
            if (!nbits) {                           /* (a side first, a random bit each) */
                bits = rnd();
                nbits = 32;
            }
            const int d = (bits & 1) ? 1 : -1;
            bits >>= 1;
            nbits--;
            for (int k = 0; k < 2; k++) {
                const int s = k ? -d : d;
                if (below[x + s] == HG_EMPTY && row[x + s] == HG_EMPTY) {
                    move(y * HG_N + x, (y + 1) * HG_N + x + s);
                    moved++;
                    break;
                }
            }
        }
        for (int x = x0; x <= x1; x++) {            /* (the row below's left cells: open again) */
            below[x] = below[x] == VACATED ? HG_EMPTY : below[x];
        }
    }
    uint8_t *row = hg_cell + HG_TOP * HG_N;
    for (int x = x0; x <= x1; x++) {
        row[x] = row[x] == VACATED ? HG_EMPTY : row[x];
    }
    return moved;
}

/* (documented in saver_hourglass_core.h) */
void hourglass_flip(void)
{
    if (!hg_cell) {
        return;
    }
    uint8_t tmp[HG_N];
    for (int y = HG_TOP; y < HG_MID; y++) {
        uint8_t *a = hg_cell + y * HG_N, *b = hg_cell + (2 * HG_MID - y) * HG_N;
        memcpy(tmp, a, HG_N);
        memcpy(a, b, HG_N);
        memcpy(b, tmp, HG_N);
    }
    hg_up = 0;
    for (int i = HG_TOP * HG_N; i < HG_MID * HG_N; i++) {
        hg_up += hg_cell[i] != HG_EMPTY && hg_cell[i] != HG_GLASS;
    }
}

/* (documented in saver_hourglass_core.h) */
uint8_t hourglass_cell(int x, int y)
{
    return hg_cell ? hg_cell[y * HG_N + x] : HG_GLASS;
}

/* (documented in saver_hourglass_core.h) */
int hourglass_grains(void)
{
    return hg_count;
}

/* (documented in saver_hourglass_core.h) */
int hourglass_above(void)
{
    return hg_up;
}

/* (documented in saver_hourglass_core.h) */
const uint16_t *hourglass_changes(int *n)
{
    *n = hg_nchg;
    return hg_chg;
}

/* (documented in saver_hourglass_core.h) */
void hourglass_changes_clear(void)
{
    for (int k = 0; k < hg_nchg; k++) {
        hg_dirty[hg_chg[k]] = 0;
    }
    hg_nchg = 0;
}
