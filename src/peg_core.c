/**
 * @file peg_core.c
 * @ingroup peg_core
 * @brief Peg solitaire: the board's jumps, the patterns, the game, and the solver.
 */
#include "peg_core.h"
#include <stdlib.h>
#include <string.h>

#define MEMO_BITS 18                    /**< the hopeless positions remembered: 2^this slots (2 MB) */
#define MEMO_SIZE (1u << MEMO_BITS)

/** the patterns: 7 rows each, 'o' a peg, '.' an empty hole, ' ' no hole */
static const char *const PATTERN[PEG_BOARDS][PEG_N] = {
    {"  ...  ", "  .o.  ", "..ooo..", "...o...", "...o...", "  ...  ", "  ...  "},   /* Cross */
    {"  ...  ", "  .o.  ", "...o...", ".ooooo.", "...o...", "  .o.  ", "  ...  "},   /* Plus */
    {"  ooo  ", "  ooo  ", "..ooo..", "..o.o..", ".......", "  ...  ", "  ...  "},   /* Fireplace */
    {"  ...  ", "  .o.  ", "..ooo..", ".ooooo.", "ooooooo", "  ...  ", "  ...  "},   /* Pyramid */
    {"  .o.  ", "  ooo  ", ".ooooo.", "...o...", "...o...", "  ooo  ", "  ooo  "},   /* Arrow */
    {"  ooo  ", "  ooo  ", "ooooooo", "ooo.ooo", "ooooooo", "  ooo  ", "  ooo  "},   /* Full */
};
/** pagodas: weights where a jump never adds up to more than it takes away (the two pegs' weights at least the
 *  landing hole's), so the pegs' total never grows: a total under the centre's weight can't finish there.
 *  (Found by integer programming; these four cut the search most.) */
static const char *const PAGODA[][PEG_N] = {
    {"  000  ", "  010  ", "0000000", "0101010", "0000000", "  010  ", "  000  "},
    {"  000  ", "  021  ", "0000000", "0202110", "0000000", "  021  ", "  000  "},
    {"  000  ", "  130  ", "0000000", "0213030", "0101010", "  120  ", "  000  "},
    {"  000  ", "  010  ", "0000000", "0101010", "0101010", "  000  ", "  010  "},
};
#define PAGODAS (int)(sizeof(PAGODA) / sizeof(PAGODA[0]))
static const char *const NAME[PEG_BOARDS] = {"Cross", "Plus", "Fireplace", "Pyramid", "Arrow", "Full"};

static peg_jump_t s_all[PEG_MAX_JUMPS]; /**< every jump the board has */
static int s_nall;                      /**< how many */
static uint64_t s_need[PEG_MAX_JUMPS];  /**< each jump's two pegs (the solver's tests: masks, no bit scans) */
static uint64_t s_land[PEG_MAX_JUMPS];  /**< ... and the hole it lands in */
static int8_t s_pagoda[PAGODAS][PEG_CELLS];   /**< PAGODA's weights, by place */
static uint8_t s_rev7[128];             /**< a row's 7 bits back to front (a mirror) */
static bool s_ready;                    /**< the tables made */

/** @brief The solver's state. (No bit scans in the search: the chip has no instruction for them, and the
 *  library's are slow; the pegs' count and pagoda totals are carried down instead.) */
typedef struct {
    uint64_t (*tr)[128];                /**< a row's pegs, to the column they become across the diagonal */
    uint64_t *memo;                     /**< hopeless positions (the symmetries' smallest; 0: a free slot) */
    uint32_t used;                      /**< slots taken */
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< the most to look at (0: no limit) */
    bool stopped;                       /**< the budget ran out */
} solver_t;

/* (documented in peg_core.h) */
bool is_peg_hole(int x, int y)
{
    return x >= 0 && y >= 0 && x < PEG_N && y < PEG_N && ((x >= 2 && x <= 4) || (y >= 2 && y <= 4));
}

/**
 * @brief The tables: every jump, and the symmetries.
 */
static void tables(void)
{
    if (s_ready) {
        return;
    }
    static const int DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    s_nall = 0;
    for (int y = 0; y < PEG_N; y++) {
        for (int x = 0; x < PEG_N; x++) {
            for (int d = 0; d < 4 && is_peg_hole(x, y); d++) {
                if (is_peg_hole(x + 2 * DX[d], y + 2 * DY[d])) {
                    s_all[s_nall++] = (peg_jump_t) {
                        (uint8_t)(y * PEG_N + x), (uint8_t)((y + DY[d]) * PEG_N + x + DX[d]),
                        (uint8_t)((y + 2 * DY[d]) * PEG_N + x + 2 * DX[d])
                    };
                }
            }
            for (int k = 0; k < PAGODAS; k++) {
                s_pagoda[k][y * PEG_N + x] = is_peg_hole(x, y) ? (int8_t)(PAGODA[k][y][x] - '0') : 0;
            }
        }
    }
    for (int i = 0; i < s_nall; i++) {
        s_need[i] = 1ull << s_all[i].from | 1ull << s_all[i].over;
        s_land[i] = 1ull << s_all[i].to;
    }
    for (int r = 0; r < 128; r++) {
        uint8_t v = 0;
        for (int b = 0; b < PEG_N; b++) {
            v |= (uint8_t)((r >> b & 1) << (PEG_N - 1 - b));
        }
        s_rev7[r] = v;
    }
    s_ready = true;
}

/* (documented in peg_core.h) */
const char *peg_board_name(peg_board_t b)
{
    return b < PEG_BOARDS ? NAME[b] : "?";
}

/* (documented in peg_core.h) */
uint64_t peg_board_pegs(peg_board_t b)
{
    uint64_t p = 0;
    for (int y = 0; y < PEG_N && b < PEG_BOARDS; y++) {
        for (int x = 0; x < PEG_N; x++) {
            if (PATTERN[b][y][x] == 'o') {
                p |= 1ull << (y * PEG_N + x);
            }
        }
    }
    return p;
}

/* (documented in peg_core.h) */
void peg_init(peg_t *g, peg_board_t b)
{
    tables();
    memset(g, 0, sizeof(*g));
    g->board = b;
    g->pegs = peg_board_pegs(b);
}

/* (documented in peg_core.h) */
int peg_count(uint64_t pegs)
{
    return __builtin_popcountll(pegs);
}

/* (documented in peg_core.h) */
int peg_jumps(uint64_t pegs, peg_jump_t *out)
{
    tables();
    int n = 0;
    for (int i = 0; i < s_nall; i++) {
        const peg_jump_t *j = &s_all[i];
        if ((pegs >> j->from & 1) && (pegs >> j->over & 1) && !(pegs >> j->to & 1)) {
            out[n++] = *j;
        }
    }
    return n;
}

/* (documented in peg_core.h) */
bool peg_jump(peg_t *g, int from, int to)
{
    peg_jump_t j[PEG_MAX_JUMPS];
    const int n = peg_jumps(g->pegs, j);
    for (int i = 0; i < n; i++) {
        if (j[i].from == from && j[i].to == to && g->moves < PEG_HIST) {
            g->hist[g->moves++] = g->pegs;
            g->pegs ^= 1ull << j[i].from | 1ull << j[i].over | 1ull << j[i].to;
            g->last = j[i];
            return true;
        }
    }
    return false;
}

/* (documented in peg_core.h) */
bool peg_undo(peg_t *g)
{
    if (!g->moves) {
        return false;
    }
    g->pegs = g->hist[--g->moves];
    g->last = (peg_jump_t) {0, 0, 0};
    return true;
}

/* (documented in peg_core.h) */
int peg_result(uint64_t pegs)
{
    peg_jump_t j[PEG_MAX_JUMPS];
    if (peg_count(pegs) == 1) {
        return pegs == 1ull << PEG_CENTRE ? 0 : 1;
    }
    return peg_jumps(pegs, j) ? -1 : 2;
}

/**
 * @brief The pegs mirrored left to right, and turned upside down.
 * @param[in] p  the pegs
 * @param[out] h  mirrored
 * @param[out] v  upside down
 * @param[out] hv  both (turned half round)
 */
static void flips(uint64_t p, uint64_t *h, uint64_t *v, uint64_t *hv)
{
    uint64_t a = 0, b = 0, c = 0;
    for (int r = 0; r < PEG_N; r++) {
        const uint64_t row = p >> (PEG_N * r) & 0x7F, rev = s_rev7[row];
        a |= rev << (PEG_N * r);
        b |= row << (PEG_N * (PEG_N - 1 - r));
        c |= rev << (PEG_N * (PEG_N - 1 - r));
    }
    *h = a;
    *v = b;
    *hv = c;
}

/**
 * @brief A position's stand-in for all its symmetric twins: the smallest of the eight (the pegs and their
 *        mirror across the diagonal, each as it is, mirrored, upside down and both).
 * @param[in] sv  the solver (its diagonal table)
 * @param[in] pegs  the pegs
 * @return that
 */
static uint64_t canonical(const solver_t *sv, uint64_t pegs)
{
    uint64_t t = 0;
    for (int r = 0; r < PEG_N; r++) {
        t |= sv->tr[r][pegs >> (PEG_N * r) & 0x7F];
    }
    uint64_t best = pegs < t ? pegs : t, s[3];
    for (int k = 0; k < 2; k++) {
        flips(k ? t : pegs, &s[0], &s[1], &s[2]);
        for (int i = 0; i < 3; i++) {
            best = s[i] < best ? s[i] : best;
        }
    }
    return best;
}

/**
 * @brief The memo's slot for a position (open addressing).
 * @param[in] sv  the solver
 * @param[in] key  the position (canonical())
 * @return the slot: the key's own, or the free one where it would go
 */
static uint32_t slot(const solver_t *sv, uint64_t key)
{
    uint64_t h = key * 0x9E3779B97F4A7C15ull;
    uint32_t i = (uint32_t)(h >> (64 - MEMO_BITS));
    while (sv->memo[i] && sv->memo[i] != key) {
        i = (i + 1) & (MEMO_SIZE - 1);
    }
    return i;
}

/**
 * @brief Can these pegs finish with one in the centre?
 * @param[in,out] sv  the solver
 * @param[in] pegs  the pegs
 * @param[in] n  how many
 * @param[in] sum  their total on each pagoda
 * @param[out] first  the jump that leads there (NULL: not wanted)
 * @return true if so (false also when stopped)
 */
static bool solve(solver_t *sv, uint64_t pegs, int n, const int *sum, peg_jump_t *first)
{
    if (++sv->nodes > sv->budget && sv->budget) {
        sv->stopped = true;
        return false;
    }
    if (n == 1) {
        return pegs == 1ull << PEG_CENTRE;
    }
    for (int k = 0; k < PAGODAS; k++) {         /* (too little weight left to reach the centre) */
        if (sum[k] < s_pagoda[k][PEG_CENTRE]) {
            return false;
        }
    }
    const uint64_t key = canonical(sv, pegs);
    const uint32_t at = slot(sv, key);
    if (sv->memo[at]) {
        return false;                           /* (seen before: hopeless) */
    }
    for (int i = 0; i < s_nall; i++) {
        if ((pegs & s_need[i]) == s_need[i] && !(pegs & s_land[i])) {
            const peg_jump_t *j = &s_all[i];
            int next[PAGODAS];
            for (int k = 0; k < PAGODAS; k++) {
                next[k] = sum[k] - s_pagoda[k][j->from] - s_pagoda[k][j->over] + s_pagoda[k][j->to];
            }
            if (solve(sv, pegs ^ s_need[i] ^ s_land[i], n - 1, next, NULL)) {
                if (first) {
                    *first = *j;
                }
                return true;
            }
            if (sv->stopped) {
                return false;
            }
        }
    }
    if (sv->used < MEMO_SIZE * 3 / 4) {         /* (a full memo: no more remembered, still right, slower) */
        sv->memo[at] = key;
        sv->used++;
    }
    return false;
}

/* (documented in peg_core.h) */
int peg_solve(uint64_t pegs, uint32_t budget, peg_jump_t *first, uint32_t *nodes)
{
    tables();
    solver_t sv = {0};
    sv.budget = budget;
    sv.memo = calloc(MEMO_SIZE, sizeof(uint64_t));
    sv.tr = malloc(sizeof(*sv.tr) * PEG_N);
    if (!sv.memo || !sv.tr) {
        free(sv.memo);
        free(sv.tr);
        return -1;
    }
    for (int r = 0; r < PEG_N; r++) {           /* (place (x, r) goes to (r, x)) */
        for (int row = 0; row < 128; row++) {
            uint64_t col = 0;
            for (int x = 0; x < PEG_N; x++) {
                col |= (uint64_t)(row >> x & 1) << (x * PEG_N + r);
            }
            sv.tr[r][row] = col;
        }
    }
    int sum[PAGODAS] = {0};
    for (int c = 0; c < PEG_CELLS; c++) {
        for (int k = 0; k < PAGODAS && (pegs >> c & 1); k++) {
            sum[k] += s_pagoda[k][c];
        }
    }
    const bool ok = solve(&sv, pegs, peg_count(pegs), sum, first);
    free(sv.memo);
    free(sv.tr);
    if (nodes) {
        *nodes = sv.nodes;
    }
    return ok ? 1 : sv.stopped ? -1 : 0;
}
