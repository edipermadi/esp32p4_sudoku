/**
 * @file sea_core.c
 * @ingroup sea_core
 * @brief Sea battle without LVGL: fleets placed apart, shots, sinking, and the board's three gunners.
 */
#include "sea_core.h"
#include <string.h>

static const uint8_t LEN[SEA_SHIPS] = {5, 4, 3, 3, 2};   /**< the ships' lengths */
#define HIT_WEIGHT 40                   /**< Hard: a way a ship could lie over a hit counts this many times more */

/**
 * @brief A small random number generator (xorshift32).
 * @param[in,out] s  its state
 * @return the next number
 */
static uint32_t rnd(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

/* (documented in sea_core.h) */
int sea_ship_len(int k)
{
    return k >= 0 && k < SEA_SHIPS ? LEN[k] : 0;
}

/**
 * @brief A ship fits: on the grid, every cell and every neighbour of it (corners too) free.
 * @param[in] ship  the grid's ships
 * @param[in] x  its first cell's column
 * @param[in] y  ... row
 * @param[in] len  its length
 * @param[in] down  down (else across)
 * @return true if so
 */
static bool fits(const uint8_t *ship, int x, int y, int len, bool down)
{
    const int x2 = down ? x : x + len - 1, y2 = down ? y + len - 1 : y;
    if (x < 0 || y < 0 || x2 >= SEA_N || y2 >= SEA_N) {
        return false;
    }
    for (int yy = y - 1; yy <= y2 + 1; yy++) {
        for (int xx = x - 1; xx <= x2 + 1; xx++) {
            if (xx >= 0 && yy >= 0 && xx < SEA_N && yy < SEA_N && ship[yy * SEA_N + xx]) {
                return false;
            }
        }
    }
    return true;
}

/* (documented in sea_core.h) */
void sea_deal(sea_grid_t *g, uint32_t *seed)
{
    for (;;) {                                  /* (a dead end, rarely: start again) */
        memset(g, 0, sizeof(*g));
        int k = 0;
        for (int tries = 0; k < SEA_SHIPS && tries < 2000; tries++) {
            const bool down = rnd(seed) & 1;
            const int x = (int)(rnd(seed) % SEA_N), y = (int)(rnd(seed) % SEA_N);
            if (!fits(g->ship, x, y, LEN[k], down)) {
                continue;
            }
            for (int i = 0; i < LEN[k]; i++) {
                g->ship[(down ? y + i : y) * SEA_N + (down ? x : x + i)] = (uint8_t)(k + 1);
            }
            k++;
        }
        if (k == SEA_SHIPS) {
            return;
        }
    }
}

/* (documented in sea_core.h) */
void sea_init(sea_t *s, int first, uint32_t seed)
{
    memset(s, 0, sizeof(*s));
    uint32_t r = seed ? seed : 0x9E3779B9u;
    sea_deal(&s->grid[0], &r);
    sea_deal(&s->grid[1], &r);
    s->turn = (uint8_t)(first & 1);
    s->last[0] = s->last[1] = -1;
}

/* (documented in sea_core.h) */
bool is_sea_sunk(const sea_grid_t *g, int k)
{
    return g->hits[k] >= LEN[k];
}

/**
 * @brief A fleet is all sunk.
 * @param[in] g  its grid
 * @return true if so
 */
static bool is_all_sunk(const sea_grid_t *g)
{
    for (int k = 0; k < SEA_SHIPS; k++) {
        if (!is_sea_sunk(g, k)) {
            return false;
        }
    }
    return true;
}

/* (documented in sea_core.h) */
int sea_result(const sea_t *s)
{
    return is_all_sunk(&s->grid[1]) ? 0 : is_all_sunk(&s->grid[0]) ? 1 : -1;
}

/**
 * @brief A ship sunk: its cells marked so, the water round it cleared.
 * @param[in,out] g  the grid
 * @param[in] k  the ship
 */
static void sink(sea_grid_t *g, int k)
{
    for (int c = 0; c < SEA_CELLS; c++) {
        if (g->ship[c] != k + 1) {
            continue;
        }
        g->seen[c] = SEA_SUNK;
        const int x = c % SEA_N, y = c / SEA_N;
        for (int yy = y - 1; yy <= y + 1; yy++) {
            for (int xx = x - 1; xx <= x + 1; xx++) {
                const int n = yy * SEA_N + xx;
                if (xx >= 0 && yy >= 0 && xx < SEA_N && yy < SEA_N && g->seen[n] == SEA_UNKNOWN) {
                    g->seen[n] = SEA_CLEAR;
                }
            }
        }
    }
}

/* (documented in sea_core.h) */
sea_shot_t sea_fire(sea_t *s, int cell)
{
    if (cell < 0 || cell >= SEA_CELLS || sea_result(s) >= 0) {
        return SEA_SHOT_BAD;
    }
    sea_grid_t *g = &s->grid[s->turn ^ 1];
    if (g->seen[cell] != SEA_UNKNOWN) {
        return SEA_SHOT_BAD;
    }
    s->shots[s->turn]++;
    s->last[s->turn] = cell;
    sea_shot_t r = SEA_SHOT_MISS;
    const int k = g->ship[cell] - 1;
    if (k < 0) {
        g->seen[cell] = SEA_MISS;
    } else {
        g->seen[cell] = SEA_HIT;
        g->hits[k]++;
        r = SEA_SHOT_HIT;
        if (is_sea_sunk(g, k)) {
            sink(g, k);
            r = SEA_SHOT_SUNK;
        }
    }
    s->turn ^= 1;
    return r;
}

/**
 * @brief A random cell among those marked.
 * @param[in] ok  1: may be picked
 * @param[in,out] seed  the random state
 * @return the cell, or -1 (none)
 */
static int pick(const uint8_t *ok, uint32_t *seed)
{
    int n = 0;
    for (int c = 0; c < SEA_CELLS; c++) {
        n += ok[c];
    }
    if (!n) {
        return -1;
    }
    int k = (int)(rnd(seed) % (uint32_t)n);
    for (int c = 0; c < SEA_CELLS; c++) {
        if (ok[c] && k-- == 0) {
            return c;
        }
    }
    return -1;
}

/**
 * @brief The unknown cells next to (across or down from) a hit still afloat.
 * @param[in] g  the grid
 * @param[out] ok  1 for each
 * @return how many
 */
static int next_to_hits(const sea_grid_t *g, uint8_t *ok)
{
    static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    int n = 0;
    memset(ok, 0, SEA_CELLS);
    for (int c = 0; c < SEA_CELLS; c++) {
        if (g->seen[c] != SEA_HIT) {
            continue;
        }
        for (int d = 0; d < 4; d++) {
            const int x = c % SEA_N + DX[d], y = c / SEA_N + DY[d];
            if (x >= 0 && y >= 0 && x < SEA_N && y < SEA_N && g->seen[y * SEA_N + x] == SEA_UNKNOWN &&
                    !ok[y * SEA_N + x]) {
                ok[y * SEA_N + x] = 1;
                n++;
            }
        }
    }
    return n;
}

/**
 * @brief Medium's follow-up: two hits or more in a line, its ends (else every side of the hits).
 * @param[in] g  the grid
 * @param[out] ok  1 for each cell worth a shot
 * @return how many
 */
static int along_hits(const sea_grid_t *g, uint8_t *ok)
{
    int n = 0;
    memset(ok, 0, SEA_CELLS);
    for (int c = 0; c < SEA_CELLS; c++) {
        if (g->seen[c] != SEA_HIT) {
            continue;
        }
        const int x = c % SEA_N, y = c / SEA_N;
        for (int down = 0; down < 2; down++) {
            const int dx = down ? 0 : 1, dy = down ? 1 : 0;
            const bool back = x - dx >= 0 && y - dy >= 0 && g->seen[(y - dy) * SEA_N + x - dx] == SEA_HIT;
            const bool on = x + dx < SEA_N && y + dy < SEA_N && g->seen[(y + dy) * SEA_N + x + dx] == SEA_HIT;
            if (back || !on) {
                continue;                       /* (a run of hits, from its first cell) */
            }
            int ex = x, ey = y;
            while (ex + dx < SEA_N && ey + dy < SEA_N && g->seen[(ey + dy) * SEA_N + ex + dx] == SEA_HIT) {
                ex += dx;
                ey += dy;
            }
            const int ends[2][2] = {{x - dx, y - dy}, {ex + dx, ey + dy}};
            for (int e = 0; e < 2; e++) {
                const int ax = ends[e][0], ay = ends[e][1];
                if (ax >= 0 && ay >= 0 && ax < SEA_N && ay < SEA_N && g->seen[ay * SEA_N + ax] == SEA_UNKNOWN &&
                        !ok[ay * SEA_N + ax]) {
                    ok[ay * SEA_N + ax] = 1;
                    n++;
                }
            }
        }
    }
    return n ? n : next_to_hits(g, ok);
}

/**
 * @brief Hard: for every ship still afloat, every way it could lie (over no miss, sunk ship or cleared water)
 *        counted on its unknown cells, ways over hits counted many times over; the likeliest cell.
 * @param[in] g  the grid
 * @param[in,out] seed  the random state (ties)
 * @return the cell, or -1
 */
static int likeliest(const sea_grid_t *g, uint32_t *seed)
{
    uint32_t w[SEA_CELLS] = {0};
    bool hits = false;
    for (int c = 0; c < SEA_CELLS; c++) {
        hits |= g->seen[c] == SEA_HIT;
    }
    for (int k = 0; k < SEA_SHIPS; k++) {
        if (is_sea_sunk(g, k)) {
            continue;                           /* (which ships are sunk is known: they're shown) */
        }
        for (int down = 0; down < 2; down++) {
            for (int y = 0; y < SEA_N; y++) {
                for (int x = 0; x < SEA_N; x++) {
                    const int x2 = down ? x : x + LEN[k] - 1, y2 = down ? y + LEN[k] - 1 : y;
                    if (x2 >= SEA_N || y2 >= SEA_N) {
                        continue;
                    }
                    int on_hits = 0;
                    bool ok = true;
                    for (int i = 0; i < LEN[k] && ok; i++) {
                        const int s = g->seen[(down ? y + i : y) * SEA_N + (down ? x : x + i)];
                        ok = s == SEA_UNKNOWN || s == SEA_HIT;
                        on_hits += s == SEA_HIT;
                    }
                    if (!ok || (hits && !on_hits)) {
                        continue;               /* (a hit afloat: only the ways through it matter) */
                    }
                    const uint32_t add = on_hits ? (uint32_t)on_hits * HIT_WEIGHT : 1;
                    for (int i = 0; i < LEN[k]; i++) {
                        const int c = (down ? y + i : y) * SEA_N + (down ? x : x + i);
                        if (g->seen[c] == SEA_UNKNOWN) {
                            w[c] += add;
                        }
                    }
                }
            }
        }
    }
    uint32_t top = 0;
    for (int c = 0; c < SEA_CELLS; c++) {
        top = w[c] > top ? w[c] : top;
    }
    if (!top) {
        return -1;
    }
    uint8_t ok[SEA_CELLS];
    for (int c = 0; c < SEA_CELLS; c++) {
        ok[c] = w[c] == top;
    }
    return pick(ok, seed);
}

/* (documented in sea_core.h) */
int sea_ai_shot(const sea_grid_t *g, sea_level_t level, uint32_t *seed)
{
    uint8_t ok[SEA_CELLS];
    int c = -1;
    if (level == SEA_HARD) {
        c = likeliest(g, seed);
    } else if (level == SEA_MEDIUM) {
        if (along_hits(g, ok)) {
            c = pick(ok, seed);
        } else {
            for (int i = 0; i < SEA_CELLS; i++) {   /* (the shortest ship left is 2: every other cell finds it) */
                ok[i] = g->seen[i] == SEA_UNKNOWN && ((i % SEA_N + i / SEA_N) & 1) == 0;
            }
            c = pick(ok, seed);
        }
    } else if (next_to_hits(g, ok) && rnd(seed) % 2) {
        c = pick(ok, seed);
    }
    if (c < 0) {                                /* (Easy, or nothing else left) */
        for (int i = 0; i < SEA_CELLS; i++) {
            ok[i] = g->seen[i] == SEA_UNKNOWN;
        }
        c = pick(ok, seed);
    }
    return c;
}
