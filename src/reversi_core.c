/**
 * @file reversi_core.c
 * @ingroup reversi_core
 * @brief Reversi without LVGL: bitboard moves and flips, and a negamax search for the board's moves.
 */
#include "reversi_core.h"
#include <string.h>

#define FILE_A   0x0101010101010101ULL  /**< the left column's squares */
#define FILE_H   0x8080808080808080ULL  /**< the right column's */
#define WIN      1000000                /**< a won game's score (plus the disc margin) */
#define INF      (WIN + 1000)           /**< more than any score */
#define HARD_NODES  60000u              /**< Hard's budget, positions (about 1 s on the board) */

/** each square's worth where the search stops: corners good, the squares next to them bad */
static const int8_t WEIGHT[REVERSI_SQUARES] = {
    100, -20, 10,  5,  5, 10, -20, 100,
    -20, -50, -2, -2, -2, -2, -50, -20,
    10,  -2,  -1, -1, -1, -1, -2,  10,
    5,   -2,  -1, -1, -1, -1, -2,  5,
    5,   -2,  -1, -1, -1, -1, -2,  5,
    10,  -2,  -1, -1, -1, -1, -2,  10,
    -20, -50, -2, -2, -2, -2, -50, -20,
    100, -20, 10,  5,  5, 10, -20, 100,
};

/** the order squares are tried in at the root and in the search: corners first, the X-squares last */
static uint8_t s_order[REVERSI_SQUARES];
static bool s_order_ready;              /**< s_order is filled */

/** @brief The search's state. */
typedef struct {
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< stop past this many (0: none) */
    bool out;                           /**< the budget ran out: this depth's scores don't count */
} search_t;

/**
 * @brief Moves a board's bits one square in a direction, nothing wrapping round an edge.
 * @param[in] b  the bits
 * @param[in] d  0..7: E, W, S, N, SE, SW, NE, NW
 * @return them moved
 */
static uint64_t shift(uint64_t b, int d)
{
    switch (d) {
    case 0:
        return (b << 1) & ~FILE_A;
    case 1:
        return (b >> 1) & ~FILE_H;
    case 2:
        return b << 8;
    case 3:
        return b >> 8;
    case 4:
        return (b << 9) & ~FILE_A;
    case 5:
        return (b << 7) & ~FILE_H;
    case 6:
        return (b >> 7) & ~FILE_A;
    default:
        return (b >> 9) & ~FILE_H;
    }
}

/**
 * @brief The squares p can play against o.
 * @param[in] p  the mover's discs
 * @param[in] o  the other's
 * @return one bit a square
 */
static uint64_t moves_of(uint64_t p, uint64_t o)
{
    const uint64_t empty = ~(p | o);
    uint64_t m = 0;
    for (int d = 0; d < 8; d++) {
        uint64_t x = shift(p, d) & o;
        for (int k = 0; k < 5; k++) {
            x |= shift(x, d) & o;
        }
        m |= shift(x, d) & empty;
    }
    return m;
}

/**
 * @brief The discs a move flips.
 * @param[in] p  the mover's discs
 * @param[in] o  the other's
 * @param[in] sq  the move (an empty square)
 * @return the o discs it traps
 */
static uint64_t flips_of(uint64_t p, uint64_t o, int sq)
{
    const uint64_t b = 1ULL << sq;
    uint64_t f = 0;
    for (int d = 0; d < 8; d++) {
        uint64_t run = 0, x = shift(b, d);
        while (x & o) {
            run |= x;
            x = shift(x, d);
        }
        if (x & p) {
            f |= run;
        }
    }
    return f;
}

/**
 * @brief Counts bits (no popcount instruction on the board's RISC-V).
 * @param[in] x  the bits
 * @return how many are set
 */
static int count(uint64_t x)
{
    int n = 0;
    for (; x; x &= x - 1) {
        n++;
    }
    return n;
}

/**
 * @brief Fills s_order: the squares by WEIGHT, best first (the same every time).
 */
static void order_init(void)
{
    if (s_order_ready) {
        return;
    }
    int n = 0;
    for (int w = 100; w >= -50; w--) {
        for (int sq = 0; sq < REVERSI_SQUARES; sq++) {
            if (WEIGHT[sq] == w) {
                s_order[n++] = (uint8_t)sq;
            }
        }
    }
    s_order_ready = true;
}

/**
 * @brief Plays a legal move on a position, passing for the other colour if it then has none.
 * @param[in,out] p  the position
 * @param[in] sq  the move
 * @param[in] f  the discs it flips (flips_of())
 */
static void apply(reversi_pos_t *p, int sq, uint64_t f)
{
    const int me = p->turn, op = me ^ 1;
    p->disc[me] |= f | (1ULL << sq);
    p->disc[op] &= ~f;
    p->turn = (uint8_t)op;
    p->passed = 0;
    if (!moves_of(p->disc[op], p->disc[me]) && moves_of(p->disc[me], p->disc[op])) {
        p->turn = (uint8_t)me;              /* the other colour has no move: it passes */
        p->passed = 1;
    }
}

/* (documented in reversi_core.h) */
void reversi_init(reversi_t *g)
{
    order_init();
    memset(g, 0, sizeof(*g));
    g->pos.disc[1] = (1ULL << 27) | (1ULL << 36);   /* d4, e5 */
    g->pos.disc[0] = (1ULL << 28) | (1ULL << 35);   /* e4, d5 */
    g->last = -1;
}

/* (documented in reversi_core.h) */
int reversi_turn(const reversi_t *g)
{
    return g->pos.turn;
}

/* (documented in reversi_core.h) */
uint64_t reversi_moves(const reversi_t *g)
{
    return moves_of(g->pos.disc[g->pos.turn], g->pos.disc[g->pos.turn ^ 1]);
}

/* (documented in reversi_core.h) */
uint64_t reversi_play(reversi_t *g, int sq)
{
    if (sq < 0 || sq >= REVERSI_SQUARES || !(reversi_moves(g) & (1ULL << sq)) || g->moves >= REVERSI_HIST) {
        return 0;
    }
    const uint64_t f = flips_of(g->pos.disc[g->pos.turn], g->pos.disc[g->pos.turn ^ 1], sq);
    g->hist[g->moves++] = g->pos;
    apply(&g->pos, sq, f);
    g->last = (int8_t)sq;
    return f;
}

/* (documented in reversi_core.h) */
bool reversi_undo(reversi_t *g)
{
    if (!g->moves) {
        return false;
    }
    g->pos = g->hist[--g->moves];
    g->last = -1;
    if (g->moves) {                         /* the move before: the square that's new since the one before it */
        const reversi_pos_t *a = &g->hist[g->moves - 1];
        const uint64_t added = (g->pos.disc[0] | g->pos.disc[1]) & ~(a->disc[0] | a->disc[1]);
        for (int sq = 0; sq < REVERSI_SQUARES; sq++) {
            if (added & (1ULL << sq)) {
                g->last = (int8_t)sq;
            }
        }
    }
    return true;
}

/* (documented in reversi_core.h) */
int reversi_cell(const reversi_t *g, int sq)
{
    const uint64_t b = 1ULL << sq;
    return g->pos.disc[0] & b ? 0 : g->pos.disc[1] & b ? 1 : -1;
}

/* (documented in reversi_core.h) */
int reversi_count(const reversi_t *g, int who)
{
    return count(g->pos.disc[who & 1]);
}

/* (documented in reversi_core.h) */
int reversi_result(const reversi_t *g)
{
    if (reversi_moves(g)) {
        return -1;                          /* (apply() passes for a side with no move while the other has one) */
    }
    const int b = reversi_count(g, 0), w = reversi_count(g, 1);
    return b > w ? 0 : w > b ? 1 : 2;
}

/**
 * @brief A position's worth to the player to move where the search stops: where the discs are, and the
 *        moves each side has.
 * @param[in] p  the position
 * @return the score (well under WIN)
 */
static int evaluate(const reversi_pos_t *p)
{
    const uint64_t a = p->disc[p->turn], b = p->disc[p->turn ^ 1];
    int s = 0;
    for (uint64_t x = a; x; x &= x - 1) {
        s += WEIGHT[__builtin_ctzll(x)];
    }
    for (uint64_t x = b; x; x &= x - 1) {
        s -= WEIGHT[__builtin_ctzll(x)];
    }
    return s + 5 * (count(moves_of(a, b)) - count(moves_of(b, a)));
}

/**
 * @brief A finished game's score for the player to move.
 * @param[in] p  the position (no moves either side)
 * @return WIN plus the margin, minus that, or 0
 */
static int final_score(const reversi_pos_t *p)
{
    const int d = count(p->disc[p->turn]) - count(p->disc[p->turn ^ 1]);
    return d > 0 ? WIN + d : d < 0 ? -WIN + d : 0;
}

/**
 * @brief The position's score for the player to move, depth moves ahead (negamax, alpha-beta).
 * @param[in] p  the position
 * @param[in,out] st  the search's counters
 * @param[in] depth  moves still to look at
 * @param[in] alpha  the least score that matters
 * @param[in] beta  the most score that matters
 * @return the score
 */
static int negamax(const reversi_pos_t *p, search_t *st, int depth, int alpha, int beta)
{
    st->nodes++;
    if (st->budget && st->nodes > st->budget) {
        st->out = true;
        return 0;
    }
    const int me = p->turn;
    const uint64_t m = moves_of(p->disc[me], p->disc[me ^ 1]);
    if (!m) {
        return final_score(p);              /* (apply() passed for a side without moves: none here means the end) */
    }
    if (depth <= 0) {
        return evaluate(p);
    }
    int best = -INF;
    for (int i = 0; i < REVERSI_SQUARES && !st->out; i++) {
        const int sq = s_order[i];
        if (!(m & (1ULL << sq))) {
            continue;
        }
        reversi_pos_t q = *p;
        apply(&q, sq, flips_of(p->disc[me], p->disc[me ^ 1], sq));
        const int s = q.turn == me ? negamax(&q, st, depth - 1, alpha, beta)      /* they passed: me again */
                      : -negamax(&q, st, depth - 1, -beta, -alpha);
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
 * @brief Every legal move's score at one depth (the ones worse than the best by more than slack only as
 *        bounds).
 * @param[in] p  the position
 * @param[in,out] st  the search's counters
 * @param[in] depth  moves ahead, the root's own included
 * @param[in] slack  how far below the best a move still gets its exact score
 * @param[out] score  each square's score (-INF: not a move)
 */
static void root_scores(const reversi_pos_t *p, search_t *st, int depth, int slack, int *score)
{
    const int me = p->turn;
    const uint64_t m = moves_of(p->disc[me], p->disc[me ^ 1]);
    int best = -INF;
    for (int i = 0; i < REVERSI_SQUARES; i++) {
        const int sq = s_order[i];
        score[sq] = -INF;
        if (!(m & (1ULL << sq)) || st->out) {
            continue;
        }
        reversi_pos_t q = *p;
        apply(&q, sq, flips_of(p->disc[me], p->disc[me ^ 1], sq));
        const int lo = best - slack - 1 > -INF ? best - slack - 1 : -INF;
        score[sq] = q.turn == me ? negamax(&q, st, depth - 1, lo, INF) : -negamax(&q, st, depth - 1, -INF, -lo);
        if (score[sq] > best) {
            best = score[sq];
        }
    }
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
 * @brief One of the moves scoring within slack of the best, at random.
 * @param[in] score  each square's score (-INF: not a move)
 * @param[in] slack  how far below the best still counts
 * @param[in,out] seed  the random state
 * @return the square, or -1 (no move)
 */
static int pick(const int *score, int slack, uint32_t *seed)
{
    int best = -INF, n = 0;
    uint8_t cand[REVERSI_SQUARES];
    for (int sq = 0; sq < REVERSI_SQUARES; sq++) {
        best = score[sq] > best ? score[sq] : best;
    }
    if (best == -INF) {
        return -1;
    }
    for (int i = 0; i < REVERSI_SQUARES; i++) {
        if (score[s_order[i]] > -INF && score[s_order[i]] >= best - slack) {
            cand[n++] = s_order[i];
        }
    }
    return cand[rnd(seed) % n];
}

/* (documented in reversi_core.h) */
int reversi_best_move(const reversi_t *g, reversi_level_t level, uint32_t seed, uint32_t *nodes)
{
    order_init();
    if (nodes) {
        *nodes = 0;
    }
    if (reversi_result(g) >= 0) {
        return -1;
    }
    search_t st = {0};
    int score[REVERSI_SQUARES];
    seed = seed ? seed : 0x9E3779B9u;
    int sq;
    if (level == REVERSI_EASY) {
        root_scores(&g->pos, &st, 1, 25, score);   /* its own move only, and any near the best */
        sq = pick(score, 25, &seed);
    } else if (level == REVERSI_MEDIUM) {
        root_scores(&g->pos, &st, 3, 0, score);
        sq = pick(score, 0, &seed);
    } else {
        const int empty = REVERSI_SQUARES - count(g->pos.disc[0] | g->pos.disc[1]);
        int done[REVERSI_SQUARES];
        root_scores(&g->pos, &st, 1, 0, done);
        st.budget = HARD_NODES;
        for (int d = 2; d <= empty; d++) {
            root_scores(&g->pos, &st, d, 0, score);
            if (st.out) {
                break;
            }
            memcpy(done, score, sizeof(done));
        }
        sq = pick(done, 0, &seed);
    }
    if (nodes) {
        *nodes = st.nodes;
    }
    return sq;
}
