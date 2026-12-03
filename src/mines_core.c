/**
 * @file mines_core.c
 * @ingroup mines_core
 * @brief Mines without LVGL: deals checked by a logic solver, flood opening, chording, flags, hints.
 */
#include "mines_core.h"
#include <string.h>

#define MAX_TRIES 4000                  /**< deals tried before the last is kept, cleared by logic or not */

/** each level's columns, rows and mines */
static const uint8_t LEVEL[3][3] = {{10, 8, 12}, {13, 10, 24}, {16, 12, 40}};

/** @brief The solver's knowledge: each cell unknown, safe (opened) or a mine (deduced). */
typedef struct {
    uint8_t known[MINES_MAX];           /**< 0 unknown, 1 safe and open, 2 a mine */
    int unknown;                        /**< cells still unknown */
    int mines_found;                    /**< cells known to be mines */
} solver_t;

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
 * @brief A cell's neighbours.
 * @param[in] g  the game (its size)
 * @param[in] cell  the cell
 * @param[out] out  gets up to 8 neighbours
 * @return how many
 */
static int neighbours(const mines_t *g, int cell, int *out)
{
    const int c = cell % g->cols, r = cell / g->cols;
    int n = 0;
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            const int rr = r + dr, cc = c + dc;
            if ((dr || dc) && rr >= 0 && rr < g->rows && cc >= 0 && cc < g->cols) {
                out[n++] = rr * g->cols + cc;
            }
        }
    }
    return n;
}

/* (documented in mines_core.h) */
void mines_init(mines_t *g, mines_level_t level, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    const int lv = level >= MINES_EASY && level <= MINES_HARD ? (int)level : MINES_EASY;
    g->level = (uint8_t)lv;
    g->cols = LEVEL[lv][0];
    g->rows = LEVEL[lv][1];
    g->mines = LEVEL[lv][2];
    g->boom = -1;
    g->seed = seed ? seed : 0x9E3779B9u;
}

/**
 * @brief Deals the mines at random, none on the first cell or next to it; counts the numbers.
 * @param[in,out] g  the game
 * @param[in] first  the first cell opened
 */
static void deal(mines_t *g, int first)
{
    const int n = g->cols * g->rows;
    int nb[8], k = neighbours(g, first, nb);
    memset(g->mine, 0, sizeof(g->mine));
    uint8_t keep_out[MINES_MAX] = {0};
    keep_out[first] = 1;
    for (int i = 0; i < k; i++) {
        keep_out[nb[i]] = 1;
    }
    for (int placed = 0; placed < g->mines;) {
        const int c = (int)(rnd(&g->seed) % (uint32_t)n);
        if (!keep_out[c] && !g->mine[c]) {
            g->mine[c] = 1;
            placed++;
        }
    }
    for (int c = 0; c < n; c++) {
        k = neighbours(g, c, nb);
        g->num[c] = 0;
        for (int i = 0; i < k; i++) {
            g->num[c] += g->mine[nb[i]];
        }
    }
}

/**
 * @brief The solver opens a cell it knows is safe (and a 0's neighbours on and on).
 * @param[in] g  the game (the deal)
 * @param[in,out] s  its knowledge
 * @param[in] cell  a safe cell
 */
static void solver_open(const mines_t *g, solver_t *s, int cell)
{
    int stack[MINES_MAX], top = 0;
    if (s->known[cell]) {
        return;
    }
    s->known[cell] = 1;
    s->unknown--;
    stack[top++] = cell;
    while (top) {
        const int c = stack[--top];
        if (g->num[c]) {
            continue;
        }
        int nb[8];
        const int k = neighbours(g, c, nb);
        for (int i = 0; i < k; i++) {
            if (!s->known[nb[i]]) {
                s->known[nb[i]] = 1;
                s->unknown--;
                stack[top++] = nb[i];
            }
        }
    }
}

/**
 * @brief An open number's unknown neighbours, and how many mines among them are still unaccounted for.
 * @param[in] g  the game
 * @param[in] s  the knowledge
 * @param[in] cell  an open cell
 * @param[out] set  gets the unknown neighbours as bits (three words: up to 192 cells)
 * @param[out] left  gets its number less the mines known around it
 * @return how many unknown neighbours
 */
static int frontier(const mines_t *g, const solver_t *s, int cell, uint64_t set[3], int *left)
{
    int nb[8], k = neighbours(g, cell, nb), n = 0;
    set[0] = set[1] = set[2] = 0;
    *left = g->num[cell];
    for (int i = 0; i < k; i++) {
        if (s->known[nb[i]] == 2) {
            (*left)--;
        } else if (!s->known[nb[i]]) {
            set[nb[i] >> 6] |= 1ULL << (nb[i] & 63);
            n++;
        }
    }
    return n;
}

/**
 * @brief Marks every cell of a set safe (opening it) or a mine.
 * @param[in] g  the game
 * @param[in,out] s  the knowledge
 * @param[in] set  the cells (bits)
 * @param[in] mine  true: mines, false: safe
 * @return true if anything was learnt
 */
static bool mark(const mines_t *g, solver_t *s, const uint64_t set[3], bool mine)
{
    bool any = false;
    for (int w = 0; w < 3; w++) {
        for (uint64_t x = set[w]; x; x &= x - 1) {
            const int c = w * 64 + __builtin_ctzll(x);
            if (s->known[c]) {
                continue;
            }
            any = true;
            if (mine) {
                s->known[c] = 2;
                s->unknown--;
                s->mines_found++;
            } else {
                solver_open(g, s, c);
            }
        }
    }
    return any;
}

/**
 * @brief Counts a set's cells.
 * @param[in] set  the cells (bits)
 * @return how many
 */
static int set_count(const uint64_t set[3])
{
    int n = 0;
    for (int w = 0; w < 3; w++) {
        for (uint64_t x = set[w]; x; x &= x - 1) {
            n++;
        }
    }
    return n;
}

/**
 * @brief One round of logic: each number alone, then pairs of numbers (one's unknowns inside the other's),
 *        then the mines left in all.
 * @param[in] g  the game (the deal)
 * @param[in,out] s  the knowledge
 * @return true if anything was learnt
 */
static bool solver_step(const mines_t *g, solver_t *s)
{
    const int n = g->cols * g->rows;
    uint64_t a[3], b[3], d[3];
    int la, lb;
    for (int c = 0; c < n; c++) {
        if (s->known[c] != 1 || !g->num[c]) {
            continue;
        }
        const int ua = frontier(g, s, c, a, &la);
        if (!ua) {
            continue;
        }
        if (la == 0 && mark(g, s, a, false)) {
            return true;
        }
        if (la == ua && mark(g, s, a, true)) {
            return true;
        }
    }
    for (int c = 0; c < n; c++) {
        if (s->known[c] != 1 || !g->num[c] || !frontier(g, s, c, a, &la)) {
            continue;
        }
        const int cc = c % g->cols, cr = c / g->cols;
        for (int dr = -2; dr <= 2; dr++) {          /* two numbers share unknowns only if within two cells */
            for (int dc = -2; dc <= 2; dc++) {
                const int rr = cr + dr, col = cc + dc, o = rr * g->cols + col;
                if ((!dr && !dc) || rr < 0 || rr >= g->rows || col < 0 || col >= g->cols || s->known[o] != 1
                        || !g->num[o]) {
                    continue;
                }
                const int ub = frontier(g, s, o, b, &lb);
                if (ub <= set_count(a) || (a[0] & ~b[0]) || (a[1] & ~b[1]) || (a[2] & ~b[2])) {
                    continue;                       /* a's unknowns not all inside b's (and fewer) */
                }
                for (int w = 0; w < 3; w++) {
                    d[w] = b[w] & ~a[w];
                }
                const int extra = lb - la, nd = ub - set_count(a);
                if (extra == 0 && mark(g, s, d, false)) {
                    return true;
                }
                if (extra == nd && mark(g, s, d, true)) {
                    return true;
                }
            }
        }
    }
    const int mines_left = g->mines - s->mines_found;
    if (s->unknown && (mines_left == 0 || mines_left == s->unknown)) {
        uint64_t all[3] = {0, 0, 0};
        for (int c = 0; c < n; c++) {
            if (!s->known[c]) {
                all[c >> 6] |= 1ULL << (c & 63);
            }
        }
        return mark(g, s, all, mines_left != 0);
    }
    return false;
}

/**
 * @brief Whether logic alone clears the deal from the first cell.
 * @param[in] g  the game (dealt)
 * @param[in] first  the first cell opened
 * @return true if every safe cell gets opened without a guess
 */
static bool solvable(const mines_t *g, int first)
{
    solver_t s;
    memset(&s, 0, sizeof(s));
    s.unknown = g->cols * g->rows;
    solver_open(g, &s, first);
    while (s.unknown > g->mines - s.mines_found && solver_step(g, &s)) {
    }
    return s.unknown == g->mines - s.mines_found;
}

/**
 * @brief Opens a cell for the player (a 0's neighbours on and on; flags in the way are left alone).
 * @param[in,out] g  the game
 * @param[in] cell  a hidden, unflagged cell without a mine
 * @return how many cells opened
 */
static int flood(mines_t *g, int cell)
{
    int stack[MINES_MAX], top = 0, opened = 0;
    g->open[cell] = 1;
    opened++;
    stack[top++] = cell;
    while (top) {
        const int c = stack[--top];
        if (g->num[c]) {
            continue;
        }
        int nb[8];
        const int k = neighbours(g, c, nb);
        for (int i = 0; i < k; i++) {
            if (!g->open[nb[i]] && !g->flag[nb[i]]) {
                g->open[nb[i]] = 1;
                opened++;
                stack[top++] = nb[i];
            }
        }
    }
    g->opened += (uint16_t)opened;
    return opened;
}

/**
 * @brief The game lost on a mine: the state, and the cell.
 * @param[in,out] g  the game
 * @param[in] cell  the mine opened
 */
static void lose(mines_t *g, int cell)
{
    g->state = MINES_LOST;
    g->boom = (int16_t)cell;
}

/**
 * @brief Won when every safe cell is open: the mines get their flags.
 * @param[in,out] g  the game
 */
static void check_won(mines_t *g)
{
    const int n = g->cols * g->rows;
    if (g->state == MINES_PLAYING && g->opened == n - g->mines) {
        g->state = MINES_WON;
        g->flags = g->mines;
        for (int c = 0; c < n; c++) {
            g->flag[c] = g->mine[c];
        }
    }
}

/* (documented in mines_core.h) */
int mines_open(mines_t *g, int cell)
{
    const int n = g->cols * g->rows;
    if (cell < 0 || cell >= n || g->state > MINES_PLAYING || g->flag[cell]) {
        return 0;
    }
    if (g->state == MINES_READY) {
        g->tries = 0;
        do {
            deal(g, cell);
            g->tries++;
        } while (!solvable(g, cell) && g->tries < MAX_TRIES);
        g->state = MINES_PLAYING;
    }
    int opened = 0;
    if (g->open[cell]) {                    /* chording: a number with its flags all placed */
        int nb[8], k = neighbours(g, cell, nb), f = 0;
        for (int i = 0; i < k; i++) {
            f += g->flag[nb[i]];
        }
        if (!g->num[cell] || f != g->num[cell]) {
            return 0;
        }
        for (int i = 0; i < k && g->state == MINES_PLAYING; i++) {
            const int c = nb[i];
            if (g->open[c] || g->flag[c]) {
                continue;
            }
            if (g->mine[c]) {
                lose(g, c);
            } else {
                opened += flood(g, c);
            }
        }
    } else if (g->mine[cell]) {
        lose(g, cell);
    } else {
        opened = flood(g, cell);
    }
    check_won(g);
    return opened;
}

/* (documented in mines_core.h) */
bool mines_flag(mines_t *g, int cell)
{
    if (cell < 0 || cell >= g->cols * g->rows || g->state > MINES_PLAYING || g->open[cell]) {
        return false;
    }
    g->flag[cell] ^= 1;
    g->flags = (uint16_t)(g->flags + (g->flag[cell] ? 1 : -1));
    return true;
}

/* (documented in mines_core.h) */
int mines_view(const mines_t *g, int cell)
{
    if (g->state == MINES_LOST) {
        if (cell == g->boom) {
            return MINES_BOOM;
        }
        if (g->flag[cell] && !g->mine[cell]) {
            return MINES_WRONG;
        }
        if (g->mine[cell] && !g->flag[cell]) {
            return MINES_MINE;
        }
    }
    if (g->open[cell]) {
        return g->num[cell];
    }
    return g->flag[cell] ? MINES_FLAG : MINES_HIDDEN;
}

/* (documented in mines_core.h) */
int mines_left(const mines_t *g)
{
    return (int)g->mines - (int)g->flags;
}

/* (documented in mines_core.h) */
int mines_hint(const mines_t *g)
{
    if (g->state != MINES_PLAYING) {
        return -1;
    }
    const int n = g->cols * g->rows;
    solver_t s;
    memset(&s, 0, sizeof(s));
    s.unknown = n;
    for (int c = 0; c < n; c++) {
        if (g->open[c]) {
            s.known[c] = 1;
            s.unknown--;
        }
    }
    for (int round = 0; round < n; round++) {
        uint8_t before[MINES_MAX];
        memcpy(before, s.known, sizeof(before));
        if (!solver_step(g, &s)) {
            return -1;
        }
        int any = -1;
        for (int c = 0; c < n; c++) {
            if (before[c] || s.known[c] != 1) {
                continue;                   /* (not newly learnt safe) */
            }
            int nb[8];
            const int k = neighbours(g, c, nb);
            for (int i = 0; i < k; i++) {
                if (g->open[nb[i]]) {
                    return c;               /* next to what's open: proved from it, not from a 0 it'd open */
                }
            }
            any = any < 0 ? c : any;
        }
        if (any >= 0) {
            return any;
        }
    }
    return -1;
}
