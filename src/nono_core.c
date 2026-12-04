/**
 * @file nono_core.c
 * @ingroup nono_core
 * @brief Nonogram without LVGL: random blob pictures kept only when a line-at-a-time solver fills them.
 */
#include "nono_core.h"
#include <string.h>

#define UNK       2                     /**< a solver cell not settled */
#define FLIPS     80                    /**< a picture's flips before a new one is drawn */

/** each level's side */
static const uint8_t SIDE[5] = {5, 8, 10, 12, 15};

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

/* (documented in nono_core.h) */
int nono_side(nono_level_t level)
{
    return SIDE[level >= NONO_5 && level <= NONO_15 ? (int)level : 0];
}

/**
 * @brief A line's runs.
 * @param[in] cells  its cells, 1 filled
 * @param[in] step  from one cell to the next
 * @param[in] n  how many
 * @param[out] clue  the runs' lengths
 * @return how many runs
 */
static int runs(const uint8_t *cells, int step, int n, uint8_t *clue)
{
    int k = 0, len = 0;
    for (int i = 0; i <= n; i++) {
        if (i < n && cells[i * step]) {
            len++;
        } else if (len) {
            if (k < NONO_CLUES) {
                clue[k] = (uint8_t)len;
            }
            k++;
            len = 0;
        }
    }
    return k;
}

/* (documented in nono_core.h) */
void nono_clues(nono_t *g)
{
    for (int i = 0; i < g->n; i++) {
        g->row_cnt[i] = (uint8_t)runs(g->sol + i * g->n, 1, g->n, g->row_clue[i]);
        g->col_cnt[i] = (uint8_t)runs(g->sol + i, g->n, g->n, g->col_clue[i]);
    }
}

/**
 * @brief One line solved as far as it goes alone: every way its runs fit what's settled, and the cells
 *        that come out the same in all of them settled.
 * @param[in,out] cell  the line's cells (0, 1 or UNK), from line[0] by step
 * @param[in] step  from one cell to the next
 * @param[in] n  how many
 * @param[in] clue  its runs
 * @param[in] k  how many
 * @return cells newly settled, -1: no way fits
 */
static int solve_line(uint8_t *cell, int step, int n, const uint8_t *clue, int k)
{
    /* the states: (i, j) = cells 0..i-1 laid out with runs 0..j-1 placed, cell i free to start anything.
       ok[i][j]: (i, j) leads to (n, k) */
    bool ok[NONO_MAX + 2][NONO_CLUES + 1];
    memset(ok, 0, sizeof(ok));
    uint8_t v[NONO_MAX];
    for (int i = 0; i < n; i++) {
        v[i] = cell[i * step];
    }
    ok[n][k] = true;
    for (int i = n - 1; i >= 0; i--) {
        for (int j = k; j >= 0; j--) {
            bool r = v[i] != 1 && ok[i + 1][j];             /* cell i empty */
            if (!r && j < k) {                              /* run j from cell i */
                const int end = i + clue[j];
                bool fits = end <= n;
                for (int c = i; fits && c < end; c++) {
                    fits = v[c] != 0;
                }
                if (fits) {
                    r = end == n ? ok[n][j + 1] : (v[end] != 1 && ok[end + 1][j + 1]);
                }
            }
            ok[i][j] = r;
        }
    }
    if (!ok[0][0]) {
        return -1;
    }
    /* forward from (0, 0) over the states that both are reached and lead on: what each cell can be */
    bool reach[NONO_MAX + 2][NONO_CLUES + 1];
    memset(reach, 0, sizeof(reach));
    reach[0][0] = true;
    bool can_fill[NONO_MAX] = {false}, can_empty[NONO_MAX] = {false};
    for (int i = 0; i < n; i++) {
        for (int j = 0; j <= k; j++) {
            if (!reach[i][j]) {
                continue;
            }
            if (v[i] != 1 && ok[i + 1][j]) {
                can_empty[i] = true;
                reach[i + 1][j] = true;
            }
            if (j < k) {
                const int end = i + clue[j];
                bool fits = end <= n;
                for (int c = i; fits && c < end; c++) {
                    fits = v[c] != 0;
                }
                if (fits && (end == n ? ok[n][j + 1] : (v[end] != 1 && ok[end + 1][j + 1]))) {
                    for (int c = i; c < end; c++) {
                        can_fill[c] = true;
                    }
                    if (end < n) {
                        can_empty[end] = true;
                        reach[end + 1][j + 1] = true;
                    } else {
                        reach[n][j + 1] = true;
                    }
                }
            }
        }
    }
    int settled = 0;
    for (int i = 0; i < n; i++) {
        if (v[i] == UNK && can_fill[i] != can_empty[i]) {
            cell[i * step] = can_fill[i] ? 1 : 0;
            settled++;
        }
    }
    return settled;
}

/* (documented in nono_core.h) */
int nono_line_solve(const nono_t *g, uint8_t *out)
{
    const int n = g->n;
    memset(out, UNK, NONO_CELLS);
    bool dirty[2][NONO_MAX];                        /* [rows, cols][i]: to look at again */
    memset(dirty, 1, sizeof(dirty));
    int left = n * n;
    for (bool again = true; again && left;) {
        again = false;
        for (int t = 0; t < 2; t++) {
            for (int i = 0; i < n; i++) {
                if (!dirty[t][i]) {
                    continue;
                }
                dirty[t][i] = false;
                uint8_t before[NONO_MAX];
                uint8_t *line = t ? out + i : out + i * n;
                const int step = t ? n : 1;
                for (int c = 0; c < n; c++) {
                    before[c] = line[c * step];
                }
                const int s = solve_line(line, step, n, t ? g->col_clue[i] : g->row_clue[i],
                                         t ? g->col_cnt[i] : g->row_cnt[i]);
                if (s < 0) {
                    return -1;
                }
                if (s) {
                    left -= s;
                    again = true;
                    for (int c = 0; c < n; c++) {
                        if (before[c] != line[c * step]) {
                            dirty[t ^ 1][c] = true;     /* (the crossing lines) */
                        }
                    }
                }
            }
        }
    }
    return left;
}

/**
 * @brief A random picture: noise smoothed into blobs, the left half mirrored to the right half the time.
 * @param[in,out] g  the puzzle (n set; sol out)
 * @param[in,out] seed  the random state
 */
static void draw_picture(nono_t *g, uint32_t *seed)
{
    const int n = g->n;
    uint8_t noise[NONO_CELLS];
    const uint32_t fill = 42 + rnd(seed) % 12;     /* % of the noise filled */
    for (int c = 0; c < n * n; c++) {
        noise[c] = rnd(seed) % 100 < fill;
    }
    const bool mirror = n >= 8 && (rnd(seed) & 1);
    for (int r = 0; r < n; r++) {
        for (int c = 0; c < n; c++) {
            const int src = mirror && c >= (n + 1) / 2 ? n - 1 - c : c;
            int sum = 0, cnt = 0;                   /* the 3 x 3 around it: filled when most are */
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    const int rr = r + dr, cc = src + dc;
                    if (rr >= 0 && rr < n && cc >= 0 && cc < n) {
                        sum += noise[rr * n + cc] * (dr || dc ? 1 : 2);
                        cnt += dr || dc ? 1 : 2;
                    }
                }
            }
            g->sol[r * n + c] = n < 8 ? noise[r * n + src] : (uint8_t)(2 * sum > cnt);
        }
    }
}

/* (documented in nono_core.h) */
void nono_init(nono_t *g, nono_level_t level, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    g->level = (uint8_t)(level >= NONO_5 && level <= NONO_15 ? level : NONO_5);
    g->n = SIDE[g->level];
    const int n = g->n;
    uint32_t s = seed ? seed : 0x2545F491u;
    uint8_t out[NONO_CELLS];
    for (;;) {
        draw_picture(g, &s);
        g->tries++;
        for (int f = 0; f < FLIPS; f++) {
            nono_clues(g);
            const int left = nono_line_solve(g, out);
            if (left == 0) {
                int filled = 0, empty_lines = 0;
                for (int c = 0; c < n * n; c++) {
                    filled += g->sol[c];
                }
                for (int i = 0; i < n; i++) {
                    empty_lines += (g->row_cnt[i] == 0) + (g->col_cnt[i] == 0);
                }
                if (filled * 4 >= n * n && filled * 4 <= n * n * 3 && empty_lines <= n / 5) {
                    return;                         /* (not nearly empty or full; hardly a line left empty) */
                }
                break;
            }
            int pick = (int)(rnd(&s) % (uint32_t)left);     /* a cell not settled, flipped */
            for (int c = 0; c < n * n; c++) {
                if (out[c] == UNK && pick-- == 0) {
                    g->sol[c] ^= 1;
                    break;
                }
            }
            g->tries++;
        }
    }
}

/* (documented in nono_core.h) */
bool nono_set(nono_t *g, int cell, nono_mark_t mark)
{
    if (cell < 0 || cell >= g->n * g->n || g->mark[cell] == (uint8_t)mark) {
        return false;
    }
    g->mark[cell] = (uint8_t)mark;
    return true;
}

/* (documented in nono_core.h) */
bool is_nono_line_done(const nono_t *g, bool is_col, int i)
{
    const int n = g->n;
    uint8_t cells[NONO_MAX], clue[NONO_CLUES];
    for (int c = 0; c < n; c++) {
        cells[c] = g->mark[is_col ? c * n + i : i * n + c] == NONO_FILL;
    }
    const int k = runs(cells, 1, n, clue);
    const int want = is_col ? g->col_cnt[i] : g->row_cnt[i];
    return k == want && memcmp(clue, is_col ? g->col_clue[i] : g->row_clue[i], (size_t)k) == 0;
}

/* (documented in nono_core.h) */
bool is_nono_solved(const nono_t *g)
{
    for (int i = 0; i < g->n; i++) {
        if (!is_nono_line_done(g, false, i) || !is_nono_line_done(g, true, i)) {
            return false;
        }
    }
    return true;
}

/* (documented in nono_core.h) */
int nono_filled(const nono_t *g)
{
    int k = 0;
    for (int c = 0; c < g->n * g->n; c++) {
        k += g->mark[c] == NONO_FILL;
    }
    return k;
}
