/**
 * @file dots_core.c
 * @ingroup dots_core
 * @brief Dots and Boxes without LVGL: lines as bits of a 64-bit word, the rules, and the board's player
 *        (heuristics, and an exact search with a table of positions for the endgame).
 */
#include "dots_core.h"
#include <stdlib.h>
#include <string.h>

#define TT_BITS   16                    /**< the search's table: 2^16 positions (1 MB, from the heap) */
#define HARD_BUDGET 60000u              /**< Hard's search: the most positions before it plays as Medium (under 1 s on the board) */

/** @brief A board size's geometry: each line's boxes, each box's lines. */
typedef struct {
    int8_t box_of[DOTS_MAX_LINES][2];   /**< the boxes either side of a line (-1: the edge) */
    uint64_t box_mask[DOTS_MAX_BOXES];  /**< each box's four lines */
    uint64_t all;                       /**< every line */
    uint8_t lines;                      /**< how many */
    uint8_t boxes;                      /**< how many */
} geo_t;

static geo_t s_geo[DOTS_MAX_SIZE + 1];  /**< by size (3..5), made at the first dots_init() of each */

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
 * @brief A size's geometry, made the first time.
 * @param[in] size  3..5
 * @return it
 */
static const geo_t *geo(int size)
{
    geo_t *G = &s_geo[size];
    if (G->lines) {
        return G;
    }
    const int H = (size + 1) * size;
    G->lines = (uint8_t)(2 * H);
    G->boxes = (uint8_t)(size * size);
    for (int l = 0; l < G->lines; l++) {
        G->box_of[l][0] = G->box_of[l][1] = -1;
    }
    for (int r = 0; r < size; r++) {
        for (int c = 0; c < size; c++) {
            const int b = r * size + c;
            const int ls[4] = {r * size + c, (r + 1) * size + c, H + r * (size + 1) + c, H + r * (size + 1) + c + 1};
            for (int k = 0; k < 4; k++) {
                G->box_mask[b] |= 1ULL << ls[k];
                G->box_of[ls[k]][G->box_of[ls[k]][0] < 0 ? 0 : 1] = (int8_t)b;
            }
        }
    }
    G->all = G->lines == 64 ? ~0ULL : (1ULL << G->lines) - 1;
    return G;
}

/**
 * @brief Bits set.
 * @param[in] x  a word
 * @return how many
 */
static int popcount64(uint64_t x)
{
    int n = 0;
    for (; x; x &= x - 1) {
        n++;
    }
    return n;
}

/**
 * @brief Boxes a line would complete.
 * @param[in] G  the geometry
 * @param[in] d  the lines drawn
 * @param[in] l  the line (not drawn)
 * @return 0..2
 */
static int completes(const geo_t *G, uint64_t d, int l)
{
    int k = 0;
    const uint64_t nd = d | (1ULL << l);
    for (int s = 0; s < 2; s++) {
        const int b = G->box_of[l][s];
        k += b >= 0 && (nd & G->box_mask[b]) == G->box_mask[b];
    }
    return k;
}

/**
 * @brief A line hands nothing over: no box beside it gets its third side.
 * @param[in] G  the geometry
 * @param[in] d  the lines drawn
 * @param[in] l  the line (not drawn)
 * @return true if so
 */
static bool is_safe(const geo_t *G, uint64_t d, int l)
{
    for (int s = 0; s < 2; s++) {
        const int b = G->box_of[l][s];
        if (b >= 0 && popcount64(d & G->box_mask[b]) == 2) {
            return false;
        }
    }
    return true;
}

/**
 * @brief A capture that changes nothing else (the line's other side is the edge, or it completes two boxes):
 *        always right to take at once.
 * @param[in] G  the geometry
 * @param[in] d  the lines drawn
 * @param[in] l  the line (not drawn)
 * @return true if so
 */
static bool is_free_capture(const geo_t *G, uint64_t d, int l)
{
    const int k = completes(G, d, l);
    return k == 2 || (k == 1 && (G->box_of[l][0] < 0 || G->box_of[l][1] < 0));
}

/**
 * @brief The boxes the other player takes by taking every box it can, one after another, after a line.
 * @param[in] G  the geometry
 * @param[in] d  the lines drawn, the line handed over included
 * @return how many
 */
static int handout(const geo_t *G, uint64_t d)
{
    int got = 0;
    for (bool more = true; more;) {
        more = false;
        for (int l = 0; l < G->lines; l++) {
            if (!(d >> l & 1)) {
                const int k = completes(G, d, l);
                if (k) {
                    d |= 1ULL << l;
                    got += k;
                    more = true;
                }
            }
        }
    }
    return got;
}

/* ------------------------------------------------------------------ the rules */

/* (documented in dots_core.h) */
void dots_init(dots_t *g, int size, int first)
{
    memset(g, 0, sizeof(*g));
    g->size = (uint8_t)(size < 3 ? 3 : size > DOTS_MAX_SIZE ? DOTS_MAX_SIZE : size);
    g->first = g->turn = (uint8_t)(first & 1);
    memset(g->owner, -1, sizeof(g->owner));
    (void)geo(g->size);
}

/* (documented in dots_core.h) */
int dots_lines(const dots_t *g)
{
    return 2 * g->size * (g->size + 1);
}

/* (documented in dots_core.h) */
bool is_dots_drawn(const dots_t *g, int line)
{
    return line >= 0 && line < dots_lines(g) && (g->drawn >> line & 1);
}

/* (documented in dots_core.h) */
int dots_play(dots_t *g, int line)
{
    const geo_t *G = geo(g->size);
    if (line < 0 || line >= G->lines || (g->drawn >> line & 1)) {
        return -1;
    }
    g->drawn |= 1ULL << line;
    g->hist[g->moves] = (uint8_t)line;
    g->who[g->moves] = g->turn;
    g->moves++;
    int k = 0;
    for (int s = 0; s < 2; s++) {
        const int b = G->box_of[line][s];
        if (b >= 0 && (g->drawn & G->box_mask[b]) == G->box_mask[b]) {
            g->owner[b] = (int8_t)g->turn;
            k++;
        }
    }
    g->score[g->turn] = (uint8_t)(g->score[g->turn] + k);
    if (!k) {
        g->turn ^= 1;
    }
    return k;
}

/* (documented in dots_core.h) */
bool dots_undo(dots_t *g)
{
    if (!g->moves) {
        return false;
    }
    const geo_t *G = geo(g->size);
    g->moves--;
    const int line = g->hist[g->moves];
    const int who = g->who[g->moves];
    for (int s = 0; s < 2; s++) {
        const int b = G->box_of[line][s];
        if (b >= 0 && g->owner[b] >= 0 && (g->drawn & G->box_mask[b]) == G->box_mask[b]) {
            g->owner[b] = -1;
            g->score[who]--;
        }
    }
    g->drawn &= ~(1ULL << line);
    g->turn = (uint8_t)who;
    return true;
}

/* (documented in dots_core.h) */
bool is_dots_over(const dots_t *g)
{
    return g->moves >= dots_lines(g);
}

/* (documented in dots_core.h) */
int dots_winner(const dots_t *g)
{
    return g->score[0] == g->score[1] ? 2 : g->score[0] < g->score[1];
}

/* (documented in dots_core.h) */
int dots_sides(const dots_t *g, int box)
{
    const geo_t *G = geo(g->size);
    return box >= 0 && box < G->boxes ? popcount64(g->drawn & G->box_mask[box]) : 0;
}

/* ------------------------------------------------------------------ the search */

/** @brief A table entry: a position's value, or a bound on it. */
typedef struct {
    uint64_t key;                       /**< the lines drawn (0: empty entry; the empty board is never stored) */
    int8_t value;                       /**< the value or bound */
    uint8_t kind;                       /**< 0 exact, 1 at least, 2 at most */
} tt_t;

/** @brief A search's state. */
typedef struct {
    const geo_t *G;                     /**< the board */
    tt_t *tt;                           /**< the table (NULL: none) */
    uint32_t nodes;                     /**< positions searched */
    uint32_t budget;                    /**< the most */
    bool over;                          /**< the budget ran out */
} search_t;

/**
 * @brief A position's slot in the table.
 * @param[in] d  the lines drawn
 * @return 0..2^TT_BITS-1
 */
static uint32_t tt_slot(uint64_t d)
{
    d *= 0x9E3779B97F4A7C15ULL;
    return (uint32_t)(d >> (64 - TT_BITS));
}

/**
 * @brief The player to move's best: the boxes still open it ends with, less the other's (negamax, alpha-beta).
 * @param[in,out] S  the search
 * @param[in] d  the lines drawn
 * @param[in] alpha  the window's low end
 * @param[in] beta  its high end
 * @return the value (meaningless once S->over)
 */
static int search(search_t *S, uint64_t d, int alpha, int beta)
{
    const geo_t *G = S->G;
    if (d == G->all) {
        return 0;
    }
    if (++S->nodes > S->budget) {
        S->over = true;
        return 0;
    }
    for (int l = 0; l < G->lines; l++) {            /* a capture that changes nothing else: taken, no choice */
        if (!(d >> l & 1) && is_free_capture(G, d, l)) {
            const int k = completes(G, d, l);
            return k + search(S, d | (1ULL << l), alpha - k, beta - k);
        }
    }
    tt_t *e = S->tt ? &S->tt[tt_slot(d)] : NULL;
    if (e && e->key == d && d) {                     /* (an empty slot's key is 0: the empty board is never looked up) */
        if (e->kind == 0 || (e->kind == 1 && e->value >= beta) || (e->kind == 2 && e->value <= alpha)) {
            return e->value;
        }
    }
    const int alpha0 = alpha;
    int best = -100;
    for (int pass = 0; pass < 3 && !S->over; pass++) {     /* captures, safe lines, the rest */
        for (int l = 0; l < G->lines && !S->over; l++) {
            if (d >> l & 1) {
                continue;
            }
            const int k = completes(G, d, l);
            const int cls = k ? 0 : is_safe(G, d, l) ? 1 : 2;
            if (cls != pass) {
                continue;
            }
            const uint64_t nd = d | (1ULL << l);
            const int v = k ? k + search(S, nd, alpha - k, beta - k) : -search(S, nd, -beta, -alpha);
            if (v > best) {
                best = v;
            }
            if (best > alpha) {
                alpha = best;
            }
            if (alpha >= beta) {
                pass = 3;
                break;
            }
        }
    }
    if (e && !S->over && d) {
        e->key = d;
        e->value = (int8_t)best;
        e->kind = best <= alpha0 ? 2 : best >= beta ? 1 : 0;
    }
    return best;
}

/**
 * @brief The best line by search, among the lines in random order.
 * @param[in] g  the game
 * @param[in] budget  the most positions
 * @param[in,out] seed  the random state
 * @param[out] nodes  positions searched
 * @return the line, -1: over the budget
 */
static int search_move(const dots_t *g, uint32_t budget, uint32_t *seed, uint32_t *nodes)
{
    const geo_t *G = geo(g->size);
    search_t S = {G, calloc((size_t)1 << TT_BITS, sizeof(tt_t)), 0, budget, false};
    uint8_t order[DOTS_MAX_LINES];
    int n = 0;
    for (int l = 0; l < G->lines; l++) {
        if (!(g->drawn >> l & 1)) {
            order[n++] = (uint8_t)l;
        }
    }
    for (int i = n - 1; i > 0; i--) {               /* (equal lines: any of them) */
        const int j = (int)(rnd(seed) % (uint32_t)(i + 1));
        const uint8_t t = order[i];
        order[i] = order[j];
        order[j] = t;
    }
    int best = -100, move = -1;
    for (int pass = 0; pass < 3 && !S.over; pass++) {
        for (int i = 0; i < n && !S.over; i++) {
            const int l = order[i];
            const int k = completes(G, g->drawn, l);
            if ((k ? 0 : is_safe(G, g->drawn, l) ? 1 : 2) != pass) {
                continue;
            }
            const uint64_t nd = g->drawn | (1ULL << l);
            const int v = k ? k + search(&S, nd, best - k, 100) : -search(&S, nd, -100, -best);
            if (!S.over && v > best) {
                best = v;
                move = l;
            }
        }
    }
    free(S.tt);
    if (nodes) {
        *nodes = S.nodes;
    }
    return S.over ? -1 : move;
}

/* (documented in dots_core.h) */
bool dots_solve(const dots_t *g, uint32_t budget, int *value)
{
    search_t S = {geo(g->size), calloc((size_t)1 << TT_BITS, sizeof(tt_t)), 0, budget, false};
    const int v = search(&S, g->drawn, -100, 100);
    free(S.tt);
    if (S.over) {
        return false;
    }
    *value = v;
    return true;
}

/**
 * @brief A line picked at random from those a test lets through.
 * @param[in] g  the game
 * @param[in] cls  -1 any undrawn line, 0 a capture, 1 a safe line
 * @param[in,out] seed  the random state
 * @return the line, -1: none
 */
static int pick(const dots_t *g, int cls, uint32_t *seed)
{
    const geo_t *G = geo(g->size);
    uint8_t c[DOTS_MAX_LINES];
    int n = 0;
    for (int l = 0; l < G->lines; l++) {
        if (g->drawn >> l & 1) {
            continue;
        }
        if (cls < 0 || (cls == 0 && completes(G, g->drawn, l)) ||
                (cls == 1 && !completes(G, g->drawn, l) && is_safe(G, g->drawn, l))) {
            c[n++] = (uint8_t)l;
        }
    }
    return n ? c[rnd(seed) % (uint32_t)n] : -1;
}

/* (documented in dots_core.h) */
int dots_best_move(const dots_t *g, dots_level_t level, uint32_t seed, uint32_t *nodes)
{
    uint32_t s = seed ? seed : 0x9E3779B9u;
    if (nodes) {
        *nodes = 0;
    }
    const geo_t *G = geo(g->size);
    if (level == DOTS_HARD) {
        int safe = 0;
        for (int l = 0; l < G->lines; l++) {
            safe += !(g->drawn >> l & 1) && is_safe(G, g->drawn, l);
        }
        if (safe <= 12) {                           /* (earlier, the search can't reach the end) */
            const int l = search_move(g, HARD_BUDGET, &s, nodes);
            if (l >= 0) {
                return l;
            }
        }
    }
    int l = pick(g, 0, &s);                         /* a box to take */
    if (l >= 0) {
        return l;
    }
    if (level == DOTS_EASY) {
        l = (rnd(&s) & 1) ? pick(g, 1, &s) : -1;
        return l >= 0 ? l : pick(g, -1, &s);
    }
    l = pick(g, 1, &s);                             /* a line handing nothing over */
    if (l >= 0) {
        return l;
    }
    int fewest = 1000, n = 0;                       /* the smallest handout */
    for (int c = 0; c < G->lines; c++) {
        if (g->drawn >> c & 1) {
            continue;
        }
        const int h = handout(G, g->drawn | (1ULL << c));
        if (h < fewest || (h == fewest && rnd(&s) % (uint32_t)(++n) == 0)) {
            if (h < fewest) {
                n = 1;
            }
            fewest = h;
            l = c;
        }
    }
    return l;
}
