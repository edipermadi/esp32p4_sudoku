/**
 * @file mancala_core.c
 * @ingroup mancala_core
 * @brief Mancala without LVGL: sowing, captures and the end on a position; Undo; the board's player (negamax
 *        with alpha-beta, a move that plays again searched as the same player's).
 */
#include "mancala_core.h"
#include <string.h>

#define STORE(who)    ((who) ? 13 : 6)  /**< a player's store */
#define FIRST(who)    ((who) ? 7 : 0)   /**< its row's first pit */
#define WIN           100000            /**< a won game's score (plus the margin) */
#define INF           0x3FFFFFFF        /**< more than any score */
#define MEDIUM_DEPTH  6                 /**< Medium's moves ahead */
#define HARD_MAX_DEPTH 40               /**< Hard's deepest */
#ifndef HARD_NODES
#define HARD_NODES    320000u           /**< Hard's node budget (Oware 3/4 of it: its positions cost more): about
                                           0.5 s a move on the board, under a second */
#endif

/**
 * @brief Seeds in a player's row.
 * @param[in] p  the position
 * @param[in] who  0 or 1
 * @return how many
 */
static int row_seeds(const mancala_pos_t *p, int who)
{
    int k = 0;
    for (int i = FIRST(who); i < FIRST(who) + MANCALA_PITS; i++) {
        k += p->pit[i];
    }
    return k;
}

/**
 * @brief The seeds in a game under a rule.
 * @param[in] p  the position
 * @return 48, or 72 for Kalah 6
 */
static int all_seeds(const mancala_pos_t *p)
{
    return 2 * MANCALA_PITS * (p->rule == MANCALA_KALAH6 ? 6 : 4);
}

/**
 * @brief Oware: a pit's sowing reaches the other row (the stores skipped).
 * @param[in] p  the position
 * @param[in] pit  one of the mover's pits
 * @return true if so
 */
static bool is_feeding(const mancala_pos_t *p, int pit)
{
    return p->pit[pit] >= FIRST(p->turn) + MANCALA_PITS - pit;
}

/**
 * @brief The player to move may sow a pit (the game not ended): one of theirs, not empty; Oware: feeding the other
 *        row if it's empty.
 * @param[in] p  the position
 * @param[in] pit  the pit
 * @return true if so
 */
static bool is_legal(const mancala_pos_t *p, int pit)
{
    const int me = p->turn;
    if (pit < FIRST(me) || pit >= FIRST(me) + MANCALA_PITS || !p->pit[pit]) {
        return false;
    }
    return p->rule != MANCALA_OWARE || row_seeds(p, me ^ 1) || is_feeding(p, pit);
}

/**
 * @brief The game is over on a position. Kalah: a row empty. Oware: more than half captured, 100 moves without a
 *        capture, or the player to move with nothing to sow (their row empty, or the other's and no move feeds it).
 * @param[in] p  the position
 * @return true if so
 */
static bool is_over(const mancala_pos_t *p)
{
    if (p->rule != MANCALA_OWARE) {
        return !row_seeds(p, 0) || !row_seeds(p, 1);
    }
    if (p->pit[STORE(0)] > all_seeds(p) / 2 || p->pit[STORE(1)] > all_seeds(p) / 2 || p->quiet >= 100) {
        return true;
    }
    for (int i = FIRST(p->turn); i < FIRST(p->turn) + MANCALA_PITS; i++) {
        if (is_legal(p, i)) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Kalah's end of a move: the last seed in the mover's store plays again; in an empty pit of theirs, a
 *        capture (with seeds opposite, or always with the empty capture).
 * @param[in,out] p  the position
 * @param[in] at  where the last seed went
 * @param[out] sow  gets what it did (NULL: not wanted)
 * @return the mover plays again
 */
static bool kalah_end(mancala_pos_t *p, int at, mancala_sow_t *sow)
{
    const int me = p->turn;
    if (at == STORE(me)) {
        return true;
    }
    if (at >= FIRST(me) && at < FIRST(me) + MANCALA_PITS && p->pit[at] == 1 &&
            (p->pit[12 - at] || p->rule == MANCALA_KALAH_EMPTY)) {
        const int got = p->pit[12 - at] + 1;   /* the last seed and the pit opposite */
        if (sow) {
            sow->took = (uint16_t)(1u << at | 1u << (12 - at));
            sow->captured = (uint8_t)got;
        }
        p->pit[STORE(me)] = (uint8_t)(p->pit[STORE(me)] + got);
        p->pit[at] = 0;
        p->pit[12 - at] = 0;
    }
    return false;
}

/**
 * @brief Oware's end of a move: the last seed in the other row making 2 or 3 takes that pit and the ones before
 *        it while they hold 2 or 3 (not if that takes the whole row: a grand slam takes nothing).
 * @param[in,out] p  the position
 * @param[in] at  where the last seed went
 * @param[out] sow  gets what it did (NULL: not wanted)
 */
static void oware_end(mancala_pos_t *p, int at, mancala_sow_t *sow)
{
    const int me = p->turn, lo = FIRST(me ^ 1);
    int got = 0, k = at;
    uint16_t took = 0;
    while (k >= lo && k < lo + MANCALA_PITS && (p->pit[k] == 2 || p->pit[k] == 3)) {
        got += p->pit[k];
        took |= (uint16_t)(1u << k);
        k--;
    }
    if (!got || got == row_seeds(p, me ^ 1)) {
        p->quiet = (uint8_t)(p->quiet < 255 ? p->quiet + 1 : 255);
        return;                                 /* (nothing taken, or the whole row: a grand slam takes nothing) */
    }
    for (int i = lo; i < lo + MANCALA_PITS; i++) {
        if (took & (1u << i)) {
            p->pit[i] = 0;
        }
    }
    p->pit[STORE(me)] = (uint8_t)(p->pit[STORE(me)] + got);
    p->quiet = 0;
    if (sow) {
        sow->took = took;
        sow->captured = (uint8_t)got;
    }
}

/**
 * @brief Sows a pit on a position (a legal one): the turn passes unless Kalah's last seed went into the mover's
 *        store; an ended game's rows swept into their own stores.
 * @param[in,out] p  the position
 * @param[in] pit  the pit
 * @param[out] sow  gets what it did (NULL: not wanted)
 */
static void sow_pos(mancala_pos_t *p, int pit, mancala_sow_t *sow)
{
    const int me = p->turn;
    const bool oware = p->rule == MANCALA_OWARE;
    int n = p->pit[pit], at = pit, k = 0;
    if (sow) {
        sow->from = (uint8_t)pit;
        sow->n = (uint8_t)n;
        sow->took = 0;
        sow->captured = 0;
    }
    p->pit[pit] = 0;
    while (n > 0) {
        at = (at + 1) % MANCALA_CELLS;
        if (at == STORE(me ^ 1) || (oware && (at == STORE(me) || at == pit))) {
            continue;                           /* (Oware: no store, nor the pit sown from) */
        }
        p->pit[at]++;
        n--;
        if (sow) {
            sow->path[k++] = (uint8_t)at;
        }
    }
    bool again = false;
    if (oware) {
        oware_end(p, at, sow);
    } else {
        again = kalah_end(p, at, sow);
    }
    if (!again) {
        p->turn ^= 1;
    }
    const bool ended = is_over(p);
    if (ended) {                                /* each row into its own store */
        for (int who = 0; who < 2; who++) {
            p->pit[STORE(who)] = (uint8_t)(p->pit[STORE(who)] + row_seeds(p, who));
            memset(p->pit + FIRST(who), 0, MANCALA_PITS);
        }
    }
    if (sow) {
        sow->again = again && !ended;
        sow->ended = ended;
    }
}

/* (documented in mancala_core.h) */
void mancala_init(mancala_t *g, int first, mancala_rule_t rule)
{
    memset(g, 0, sizeof(*g));
    g->pos.rule = (uint8_t)(rule < MANCALA_RULES ? rule : MANCALA_KALAH4);
    for (int w = 0; w < 2; w++) {
        memset(g->pos.pit + FIRST(w), g->pos.rule == MANCALA_KALAH6 ? 6 : 4, MANCALA_PITS);
    }
    g->first = (uint8_t)(first & 1);
    g->pos.turn = g->first;
    g->last = -1;
}

/* (documented in mancala_core.h) */
int mancala_seeds(const mancala_t *g)
{
    return all_seeds(&g->pos);
}

/* (documented in mancala_core.h) */
int mancala_turn(const mancala_t *g)
{
    return g->pos.turn;
}

/* (documented in mancala_core.h) */
int mancala_result(const mancala_t *g)
{
    if (!is_over(&g->pos)) {
        return -1;
    }
    const int a = g->pos.pit[6], b = g->pos.pit[13];
    return a > b ? 0 : b > a ? 1 : 2;
}

/* (documented in mancala_core.h) */
bool is_mancala_playable(const mancala_t *g, int pit)
{
    return pit >= 0 && pit < MANCALA_CELLS && is_legal(&g->pos, pit) && mancala_result(g) < 0;
}

/* (documented in mancala_core.h) */
bool mancala_play(mancala_t *g, int pit, mancala_sow_t *sow)
{
    if (!is_mancala_playable(g, pit)) {
        return false;
    }
    if (g->undo == MANCALA_HIST) {              /* (full: the oldest drops off) */
        memmove(g->hist, g->hist + 1, sizeof(g->hist[0]) * (MANCALA_HIST - 1));
        g->undo--;
    }
    g->hist[g->undo++] = g->pos;
    sow_pos(&g->pos, pit, sow);
    g->moves++;
    g->last = (int8_t)pit;
    return true;
}

/* (documented in mancala_core.h) */
bool mancala_undo(mancala_t *g)
{
    if (!g->undo) {
        return false;
    }
    g->pos = g->hist[--g->undo];
    g->moves--;
    g->last = -1;
    return true;
}

/* ---------------------------------------------------------------- the board's player */

/** @brief A search's counters. */
typedef struct {
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< ... at most (0: no limit) */
    bool out;                           /**< the budget ran out: the search's result doesn't count */
} search_t;

/**
 * @brief A position's score for a player: an ended game's margin (WIN past it), else the stores' difference
 *        and a little for the seeds on its side.
 * @param[in] p  the position
 * @param[in] who  0 or 1
 * @return the score
 */
static int evaluate(const mancala_pos_t *p, int who)
{
    const int store = p->pit[STORE(who)] - p->pit[STORE(who ^ 1)];
    if (is_over(p)) {
        return store > 0 ? WIN + store : store < 0 ? -WIN + store : 0;
    }
    const int half = all_seeds(p) / 2;
    if (p->pit[STORE(who)] > half) {                    /* more than half: won whatever happens */
        return WIN + store;
    }
    if (p->pit[STORE(who ^ 1)] > half) {
        return -WIN + store;
    }
    return 4 * store + row_seeds(p, who) - row_seeds(p, who ^ 1);
}

/**
 * @brief The moves of the player to move, the promising first: those ending in the store (another turn), then
 *        the rest from the store's end of the row.
 * @param[in] p  the position
 * @param[out] order  gets the pits
 * @return how many
 */
static int moves_of(const mancala_pos_t *p, int *order)
{
    const int me = p->turn;
    int n = 0;
    for (int i = MANCALA_PITS - 1; i >= 0; i--) {       /* another turn first (Kalah) */
        const int pit = FIRST(me) + i;
        if (is_legal(p, pit) && p->pit[pit] == MANCALA_PITS - i) {
            order[n++] = pit;
        }
    }
    for (int i = MANCALA_PITS - 1; i >= 0; i--) {
        const int pit = FIRST(me) + i;
        if (is_legal(p, pit) && p->pit[pit] != MANCALA_PITS - i) {
            order[n++] = pit;
        }
    }
    return n;
}

/**
 * @brief A position's score for the player to move, n moves ahead (negamax, alpha-beta; another turn is the
 *        same player's, so its score isn't negated).
 * @param[in] p  the position
 * @param[in,out] st  the counters
 * @param[in] depth  moves ahead
 * @param[in] alpha  the least score that matters
 * @param[in] beta  the most score that matters
 * @return the score
 */
static int negamax(const mancala_pos_t *p, search_t *st, int depth, int alpha, int beta)
{
    st->nodes++;
    if (st->budget && st->nodes > st->budget) {
        st->out = true;
        return 0;
    }
    const int me = p->turn;
    const int half = all_seeds(p) / 2;
    if (depth <= 0 || is_over(p) || p->pit[STORE(0)] > half || p->pit[STORE(1)] > half) {
        return evaluate(p, me);
    }
    int order[MANCALA_PITS];
    const int n = moves_of(p, order);
    int best = -INF;
    for (int i = 0; i < n && !st->out; i++) {
        mancala_pos_t c = *p;
        sow_pos(&c, order[i], NULL);
        const int s = c.turn == me ? negamax(&c, st, depth - 1, alpha, beta) : -negamax(&c, st, depth - 1, -beta, -alpha);
        if (s > best) {
            best = s;
        }
        if (s > alpha) {
            alpha = s;
        }
        if (alpha >= beta) {
            break;
        }
    }
    return best;
}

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
 * @brief The root's moves searched to a depth: one of the best, at random.
 * @param[in] p  the position
 * @param[in,out] st  the counters
 * @param[in] depth  moves ahead, the root's own included
 * @param[in,out] seed  the random state
 * @param[out] score  gets the best score
 * @return the pit
 */
static int root(const mancala_pos_t *p, search_t *st, int depth, uint32_t *seed, int *score)
{
    int order[MANCALA_PITS];
    const int n = moves_of(p, order);
    int best = -INF, move = n ? order[0] : -1, ties = 0;
    for (int i = 0; i < n && !st->out; i++) {
        mancala_pos_t c = *p;
        sow_pos(&c, order[i], NULL);
        /* (a window one wider than the best so far, so an equal move gets its exact score) */
        const int s = c.turn == p->turn ? negamax(&c, st, depth - 1, best > -INF ? best - 1 : -INF, INF)
                      : -negamax(&c, st, depth - 1, -INF, best > -INF ? -best + 1 : INF);
        if (st->out) {
            break;
        }
        if (s > best) {
            best = s;
            move = order[i];
            ties = 1;
        } else if (s == best && rnd(seed) % (uint32_t)++ties == 0) {
            move = order[i];
        }
    }
    *score = best;
    return move;
}

/* (documented in mancala_core.h) */
int mancala_best_move(const mancala_t *g, mancala_level_t level, uint32_t seed, uint32_t *nodes)
{
    if (nodes) {
        *nodes = 0;
    }
    if (mancala_result(g) >= 0) {
        return -1;
    }
    seed = seed ? seed : 0x9E3779B9u;
    search_t st = {0};
    int score, move;
    if (level == MANCALA_EASY) {
        if (rnd(&seed) % 3 == 0) {                      /* any move */
            int order[MANCALA_PITS];
            const int n = moves_of(&g->pos, order);
            move = order[rnd(&seed) % (uint32_t)n];
        } else {
            move = root(&g->pos, &st, 1, &seed, &score);
        }
    } else if (level == MANCALA_MEDIUM) {
        move = root(&g->pos, &st, MEDIUM_DEPTH, &seed, &score);
    } else {
        move = root(&g->pos, &st, 1, &seed, &score);
        st.budget = g->pos.rule == MANCALA_OWARE ? HARD_NODES / 4 * 3 : HARD_NODES;
        for (int d = 2; d <= HARD_MAX_DEPTH; d++) {
            int s;
            const int m = root(&g->pos, &st, d, &seed, &s);
            if (st.out) {
                break;
            }
            move = m;
            if (s > WIN || s < -WIN) {
                break;                                  /* settled: deeper changes nothing */
            }
        }
    }
    if (nodes) {
        *nodes = st.nodes;
    }
    return move;
}
