/**
 * @file lights_core.c
 * @ingroup lights_core
 * @brief Lights Out without LVGL: the presses as a linear system over GF(2), solved by Gaussian elimination;
 *        the deal.
 */
#include "lights_core.h"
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

/**
 * @brief The bits set in a word.
 * @param[in] v  the word
 * @return how many
 */
static int bits(uint64_t v)
{
    int k = 0;
    for (; v; v &= v - 1) {
        k++;
    }
    return k;
}

/* (documented in lights_core.h) */
int lights_side(lights_level_t level)
{
    return 3 + (level >= LIGHTS_3 && level <= LIGHTS_7 ? (int)level : 0);
}

/* (documented in lights_core.h) */
uint64_t lights_mask(int cell, int n)
{
    const int r = cell / n, c = cell % n;
    uint64_t m = 1ull << cell;
    m |= r > 0 ? 1ull << (cell - n) : 0;
    m |= r < n - 1 ? 1ull << (cell + n) : 0;
    m |= c > 0 ? 1ull << (cell - 1) : 0;
    m |= c < n - 1 ? 1ull << (cell + 1) : 0;
    return m;
}

/* (documented in lights_core.h) */
bool lights_solve(uint64_t on, int n, uint64_t *presses)
{
    /* row i: the presses that switch light i (lights_mask() is symmetric: press j switches light i just when
     * press i switches light j), and light i in the right-hand side */
    const int cells = n * n;
    uint64_t row[LIGHTS_CELLS];
    bool rhs[LIGHTS_CELLS];
    int pivot_col[LIGHTS_CELLS];
    for (int i = 0; i < cells; i++) {
        row[i] = lights_mask(i, n);
        rhs[i] = (on >> i) & 1;
    }
    int rank = 0;
    uint64_t pivots = 0;
    for (int col = 0; col < cells && rank < cells; col++) {
        int p = -1;
        for (int i = rank; i < cells && p < 0; i++) {
            p = (row[i] >> col) & 1 ? i : -1;
        }
        if (p < 0) {
            continue;                                   /* a free press */
        }
        const uint64_t tr = row[p];
        const bool tb = rhs[p];
        row[p] = row[rank];
        rhs[p] = rhs[rank];
        row[rank] = tr;
        rhs[rank] = tb;
        for (int i = 0; i < cells; i++) {               /* (all the others: reduced row echelon form) */
            if (i != rank && ((row[i] >> col) & 1)) {
                row[i] ^= row[rank];
                rhs[i] ^= rhs[rank];
            }
        }
        pivot_col[rank++] = col;
        pivots |= 1ull << col;
    }
    for (int i = rank; i < cells; i++) {
        if (rhs[i]) {                                   /* 0 = 1: no presses clear it */
            *presses = 0;
            return false;
        }
    }
    /* one solution: the free presses off; then each free press on alone, with the pivots it forces, changes
     * no light: try every mix of those for the fewest presses */
    uint64_t x = 0;
    for (int r = 0; r < rank; r++) {
        x |= rhs[r] ? 1ull << pivot_col[r] : 0;
    }
    uint64_t nul[LIGHTS_CELLS];
    int k = 0;
    for (int f = 0; f < cells; f++) {
        if ((pivots >> f) & 1) {
            continue;
        }
        uint64_t v = 1ull << f;
        for (int r = 0; r < rank; r++) {
            v |= (row[r] >> f) & 1 ? 1ull << pivot_col[r] : 0;
        }
        nul[k++] = v;
    }
    uint64_t best = x;
    if (k <= 16) {                                      /* (4 x 4: 4, 5 x 5: 2; the other sizes 0) */
        for (uint32_t m = 1; m < (1u << k); m++) {
            uint64_t y = x;
            for (int j = 0; j < k; j++) {
                y ^= (m >> j) & 1 ? nul[j] : 0;
            }
            best = bits(y) < bits(best) ? y : best;
        }
    }
    *presses = best;
    return true;
}

/* (documented in lights_core.h) */
void lights_init(lights_t *g, lights_level_t level, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->level = (uint8_t)(level >= LIGHTS_3 && level <= LIGHTS_7 ? level : LIGHTS_5);
    g->n = (uint8_t)lights_side((lights_level_t)g->level);
    const int n = g->n, cells = n * n;
    uint32_t s = seed ? seed : 0x2F6B4A1Du;
    uint64_t sol = 0;
    do {
        uint64_t on = 0;
        for (int c = 0; c < cells; c++) {
            on ^= rnd(&s) & 0x100 ? lights_mask(c, n) : 0;   /* each cell pressed or not */
        }
        g->on = on;
        lights_solve(on, n, &sol);
    } while (bits(sol) < n);                            /* (cleared already, or a few presses from it) */
    g->start = g->on;
    g->best = (uint8_t)bits(sol);
}

/* (documented in lights_core.h) */
void lights_restart(lights_t *g)
{
    g->on = g->start;
    g->presses = 0;
}

/* (documented in lights_core.h) */
bool lights_press(lights_t *g, int cell)
{
    if (cell < 0 || cell >= g->n * g->n || is_lights_solved(g)) {
        return false;
    }
    g->on ^= lights_mask(cell, g->n);
    g->presses++;
    return true;
}

/* (documented in lights_core.h) */
bool is_lights_solved(const lights_t *g)
{
    return g->on == 0;
}

/* (documented in lights_core.h) */
int lights_lit(const lights_t *g)
{
    return bits(g->on);
}
