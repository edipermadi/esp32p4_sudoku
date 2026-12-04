/**
 * @file slide_core.c
 * @ingroup slide_core
 * @brief Sliding tiles without LVGL: the shuffle, the parity that says it can be solved, sliding.
 */
#include "slide_core.h"
#include <string.h>

/**
 * @brief A small random number generator (xorshift32).
 * @param[in,out] s  its state (not 0)
 * @return the next number
 */
static uint32_t rnd(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* (documented in slide_core.h) */
int slide_side(slide_level_t level)
{
    return 3 + (level >= SLIDE_3 && level <= SLIDE_5 ? (int)level : 0);
}

/* (documented in slide_core.h) */
bool is_slide_solvable(const uint8_t *tile, int n)
{
    int inv = 0, space_row = 0;
    for (int i = 0; i < n * n; i++) {
        if (!tile[i]) {
            space_row = i / n;
            continue;
        }
        for (int j = i + 1; j < n * n; j++) {
            inv += tile[j] && tile[j] < tile[i];
        }
    }
    if (n & 1) {
        return !(inv & 1);
    }
    return ((inv + (n - space_row)) & 1) == 1;      /* (the space's row counted from the bottom, from 1) */
}

/* (documented in slide_core.h) */
void slide_init(slide_t *g, slide_level_t level, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->level = (uint8_t)(level >= SLIDE_3 && level <= SLIDE_5 ? level : SLIDE_3);
    g->n = (uint8_t)slide_side((slide_level_t)g->level);
    const int cells = g->n * g->n;
    uint32_t s = seed ? seed : 0x6C8E9CF5u;
    do {
        for (int i = 0; i < cells; i++) {
            g->tile[i] = (uint8_t)((i + 1) % cells);
        }
        for (int i = cells - 1; i > 0; i--) {
            const int j = (int)(rnd(&s) % (uint32_t)(i + 1));
            const uint8_t t = g->tile[i];
            g->tile[i] = g->tile[j];
            g->tile[j] = t;
        }
        if (!is_slide_solvable(g->tile, g->n)) {    /* two tiles swapped: the other half of the orders */
            const int a = g->tile[0] ? 0 : 2, b = g->tile[1] ? 1 : 2;
            const uint8_t t = g->tile[a];
            g->tile[a] = g->tile[b];
            g->tile[b] = t;
        }
        for (int i = 0; i < cells; i++) {
            if (!g->tile[i]) {
                g->space = (uint8_t)i;
            }
        }
    } while (is_slide_solved(g));
}

/* (documented in slide_core.h) */
int slide_tap(slide_t *g, int cell)
{
    const int n = g->n;
    if (cell < 0 || cell >= n * n || cell == g->space || is_slide_solved(g)) {
        return 0;
    }
    const int r = cell / n, c = cell % n, sr = g->space / n, sc = g->space % n;
    int step;
    if (r == sr) {
        step = c < sc ? -1 : 1;                     /* from the space toward the tile */
    } else if (c == sc) {
        step = r < sr ? -n : n;
    } else {
        return 0;
    }
    int moved = 0;
    for (int at = g->space; at != cell; at += step) {
        g->tile[at] = g->tile[at + step];
        moved++;
    }
    g->tile[cell] = 0;
    g->space = (uint8_t)cell;
    g->moves = (uint16_t)(g->moves + moved);
    return moved;
}

/* (documented in slide_core.h) */
int slide_in_place(const slide_t *g)
{
    int k = 0;
    for (int i = 0; i < g->n * g->n - 1; i++) {
        k += g->tile[i] == i + 1;
    }
    return k;
}

/* (documented in slide_core.h) */
bool is_slide_solved(const slide_t *g)
{
    return slide_in_place(g) == g->n * g->n - 1;
}
