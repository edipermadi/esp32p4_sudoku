/**
 * @file morris_core.c
 * @ingroup morris_core
 * @brief Nine Men's Morris: the board's lines and mills, the moves, the game, and the board's search.
 */
#include "morris_core.h"
#include <stdlib.h>
#include <string.h>

#define WIN          100000             /**< a won position's score (less the plies it took) */
#define INF          (WIN + 1000)       /**< more than any score */
#define PIECE        100                /**< a piece's worth */
#define MAX_PLY      32                 /**< no line goes deeper */
#define EASY_DEPTH   2                  /**< Easy's look ahead, moves */
#define MEDIUM_DEPTH 4                  /**< Medium's */
#define MEDIUM_NODES 12000u             /**< Medium's budget, positions (a fifth of a second on the board) */
#define HARD_NODES   60000u             /**< Hard's budget, positions (about a second on the board) */
#define EASY_SLIP    25                 /**< Easy's chance of a random move, % */
#define ALL          0xFFFFFFu          /**< every point */
#define MILLS        16                 /**< lines of three */

static uint32_t s_adj[MORRIS_POINTS];   /**< each point's neighbours along the lines */
static uint32_t s_mill[MILLS];          /**< each line of three */
static uint8_t s_mills_of[MORRIS_POINTS][2];  /**< the two lines through each point */
static bool s_ready;                    /**< the tables made */

/** @brief A search's state. */
typedef struct {
    morris_move_t (*buf)[MORRIS_MAX_MOVES];   /**< each ply's moves (malloc: kept off the task's stack) */
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< stop after this many (0: no limit) */
    bool stopped;                       /**< the budget ran out */
} search_t;

/**
 * @brief The board's tables: the point at (ring, k) is ring * 8 + k, k going round from the top left corner,
 *        clockwise; odd k are the sides' middles, joined to the next ring in.
 */
static void tables(void)
{
    if (s_ready) {
        return;
    }
    int n = 0;
    uint8_t used[MORRIS_POINTS] = {0};
    for (int r = 0; r < 3; r++) {
        for (int k = 0; k < 8; k++) {
            const int p = r * 8 + k;
            s_adj[p] = 1u << (r * 8 + (k + 1) % 8) | 1u << (r * 8 + (k + 7) % 8);
            if (k & 1) {
                if (r > 0) {
                    s_adj[p] |= 1u << (p - 8);
                }
                if (r < 2) {
                    s_adj[p] |= 1u << (p + 8);
                }
            }
        }
        for (int k = 0; k < 8; k += 2) {            /* the square's sides */
            s_mill[n++] = 1u << (r * 8 + k) | 1u << (r * 8 + k + 1) | 1u << (r * 8 + (k + 2) % 8);
        }
    }
    for (int k = 1; k < 8; k += 2) {                /* across the rings */
        s_mill[n++] = 1u << k | 1u << (8 + k) | 1u << (16 + k);
    }
    for (int i = 0; i < MILLS; i++) {
        for (uint32_t b = s_mill[i]; b; b &= b - 1) {
            const int p = __builtin_ctz(b);
            s_mills_of[p][used[p]++] = (uint8_t)i;
        }
    }
    s_ready = true;
}

/**
 * @brief Pieces in a set.
 * @param[in] x  the set
 * @return how many
 */
static int count(uint32_t x)
{
    return __builtin_popcount(x);
}

/* (documented in morris_core.h) */
void morris_xy(int pt, int *x, int *y)
{
    static const int8_t DX[8] = {0, 1, 2, 2, 2, 1, 0, 0}, DY[8] = {0, 0, 0, 1, 2, 2, 2, 1};
    const int r = pt / 8, k = pt % 8, side = 3 - r;  /* (a ring's half side, in grid steps) */
    *x = r + DX[k] * side;
    *y = r + DY[k] * side;
}

/* (documented in morris_core.h) */
int morris_point(int x, int y)
{
    for (int p = 0; p < MORRIS_POINTS; p++) {
        int px, py;
        morris_xy(p, &px, &py);
        if (px == x && py == y) {
            return p;
        }
    }
    return -1;
}

/* (documented in morris_core.h) */
bool is_morris_adjacent(int a, int b)
{
    tables();
    return a >= 0 && b >= 0 && a < MORRIS_POINTS && b < MORRIS_POINTS && (s_adj[a] >> b & 1);
}

/* (documented in morris_core.h) */
void morris_start(morris_pos_t *p)
{
    tables();
    memset(p, 0, sizeof(*p));
    p->hand[0] = p->hand[1] = MORRIS_PIECES;
}

/* (documented in morris_core.h) */
void morris_init(morris_t *g, int first)
{
    morris_start(&g->pos);
    g->pos.turn = (uint8_t)first;
    g->last.to = -1;
    g->moves = 0;
}

/* (documented in morris_core.h) */
int morris_at(const morris_pos_t *p, int pt)
{
    return (p->men[0] >> pt & 1) ? 1 : (p->men[1] >> pt & 1) ? 2 : 0;
}

/* (documented in morris_core.h) */
bool is_morris_in_mill(uint32_t men, int pt)
{
    tables();
    for (int i = 0; i < 2; i++) {
        const uint32_t m = s_mill[s_mills_of[pt][i]];
        if ((men & m) == m) {
            return true;
        }
    }
    return false;
}

/**
 * @brief A side's pieces that are in mills.
 * @param[in] men  its pieces
 * @return those in a mill
 */
static uint32_t in_mills(uint32_t men)
{
    uint32_t in = 0;
    for (int i = 0; i < MILLS; i++) {
        if ((men & s_mill[i]) == s_mill[i]) {
            in |= s_mill[i];
        }
    }
    return in;
}

/* (documented in morris_core.h) */
int morris_phase(const morris_pos_t *p, int side)
{
    return p->hand[side] ? 0 : count(p->men[side]) <= 3 ? 2 : 1;
}

/**
 * @brief Adds a move, one for each piece it can take if it makes a mill.
 * @param[in] p  the position
 * @param[in] own  the side's pieces after it
 * @param[in] from  the point left (-1: placed)
 * @param[in] to  where it goes
 * @param[in] take  the pieces a mill may take (morris_moves() works them out once)
 * @param[in,out] out  the moves
 * @param[in] n  how many so far
 * @return how many now
 */
static int add(const morris_pos_t *p, uint32_t own, int from, int to, uint32_t take, morris_move_t *out, int n)
{
    if (is_morris_in_mill(own, to) && take) {
        for (uint32_t b = take; b && n < MORRIS_MAX_MOVES; b &= b - 1) {
            out[n++] = (morris_move_t) {(int8_t)from, (int8_t)to, (int8_t)__builtin_ctz(b)};
        }
    } else if (n < MORRIS_MAX_MOVES) {
        out[n++] = (morris_move_t) {(int8_t)from, (int8_t)to, -1};
    }
    (void)p;
    return n;
}

/* (documented in morris_core.h) */
int morris_moves(const morris_pos_t *p, morris_move_t *out)
{
    tables();
    const int t = p->turn;
    const uint32_t own = p->men[t], opp = p->men[t ^ 1], empty = ALL & ~(own | opp);
    uint32_t take = opp & ~in_mills(opp);
    if (!take) {
        take = opp;                                 /* (all in mills: any of them) */
    }
    int n = 0;
    const int phase = morris_phase(p, t);
    if (phase == 0) {
        for (uint32_t e = empty; e; e &= e - 1) {
            const int to = __builtin_ctz(e);
            n = add(p, own | 1u << to, -1, to, take, out, n);
        }
        return n;
    }
    for (uint32_t f = own; f; f &= f - 1) {
        const int from = __builtin_ctz(f);
        for (uint32_t e = empty & (phase == 2 ? ALL : s_adj[from]); e; e &= e - 1) {
            const int to = __builtin_ctz(e);
            n = add(p, (own & ~(1u << from)) | 1u << to, from, to, take, out, n);
        }
    }
    return n;
}

/* (documented in morris_core.h) */
void morris_apply(morris_pos_t *p, const morris_move_t *m)
{
    const int t = p->turn;
    if (m->from < 0) {
        p->hand[t]--;
    } else {
        p->men[t] &= ~(1u << m->from);
    }
    p->men[t] |= 1u << m->to;
    if (m->take >= 0) {
        p->men[t ^ 1] &= ~(1u << m->take);
        p->quiet = 0;
    } else if (!p->hand[0] && !p->hand[1] && m->from >= 0 && p->quiet < 255) {
        p->quiet++;
    }
    p->turn ^= 1;
}

/* (documented in morris_core.h) */
int morris_result(const morris_pos_t *p)
{
    const int t = p->turn;
    if (count(p->men[t]) + p->hand[t] < 3) {
        return t ^ 1;
    }
    morris_move_t m[MORRIS_MAX_MOVES];
    if (!morris_moves(p, m)) {
        return t ^ 1;
    }
    return p->quiet >= MORRIS_QUIET ? 2 : -1;
}

/* (documented in morris_core.h) */
void morris_play(morris_t *g, const morris_move_t *m)
{
    if (g->moves < MORRIS_HIST) {
        g->hist[g->moves] = g->pos;
    } else {                                    /* (the oldest forgotten) */
        memmove(g->hist, g->hist + 1, sizeof(g->hist) - sizeof(g->hist[0]));
        g->hist[MORRIS_HIST - 1] = g->pos;
    }
    morris_apply(&g->pos, m);
    g->last = *m;
    g->moves++;
}

/* (documented in morris_core.h) */
bool morris_undo(morris_t *g)
{
    const int kept = g->moves < MORRIS_HIST ? g->moves : MORRIS_HIST;
    if (!kept) {
        return false;
    }
    if (g->moves <= MORRIS_HIST) {
        g->pos = g->hist[g->moves - 1];
    } else {
        g->pos = g->hist[MORRIS_HIST - 1];
        memmove(g->hist + 1, g->hist, sizeof(g->hist) - sizeof(g->hist[0]));   /* (one fewer can be undone) */
    }
    g->moves--;
    g->last.to = -1;
    return true;
}

/**
 * @brief A side's worth: its pieces, lines of two with the third point empty (a mill to come), and, once
 *        moving, its pieces' room to move.
 * @param[in] p  the position
 * @param[in] side  0 white, 1 black
 * @return the score
 */
static int side_score(const morris_pos_t *p, int side)
{
    const uint32_t own = p->men[side], opp = p->men[side ^ 1], empty = ALL & ~(own | opp);
    int s = (count(own) + p->hand[side]) * PIECE;
    for (int i = 0; i < MILLS; i++) {
        const uint32_t m = s_mill[i];
        if (count(own & m) == 2 && (empty & m)) {
            s += 12;                                /* (one more piece makes a mill) */
        } else if ((own & m) == m) {
            s += 8;                                 /* (a mill: it can open and close again) */
        }
    }
    if (morris_phase(p, side) == 1) {
        for (uint32_t f = own; f; f &= f - 1) {
            const int free = count(s_adj[__builtin_ctz(f)] & empty);
            s += free ? 3 * free : -10;             /* (room to move; a piece shut in) */
        }
    }
    return s;
}

/**
 * @brief The position from the side to move's point of view.
 * @param[in] p  the position
 * @return the score
 */
static int evaluate(const morris_pos_t *p)
{
    return side_score(p, p->turn) - side_score(p, p->turn ^ 1);
}

/**
 * @brief Negamax with alpha-beta (taking moves looked at first).
 * @param[in] p  the position
 * @param[in,out] st  the search's state
 * @param[in] depth  moves left to look
 * @param[in] ply  moves from the root
 * @param[in] alpha  the window
 * @param[in] beta  ...
 * @return the score, for the side to move
 */
static int negamax(const morris_pos_t *p, search_t *st, int depth, int ply, int alpha, int beta)
{
    st->nodes++;
    if (st->budget && st->nodes > st->budget) {
        st->stopped = true;
        return 0;
    }
    const int t = p->turn;
    if (count(p->men[t]) + p->hand[t] < 3) {
        return -WIN + ply;
    }
    if (p->quiet >= MORRIS_QUIET) {
        return 0;
    }
    morris_move_t *m = st->buf[ply];
    const int n = morris_moves(p, m);
    if (!n) {
        return -WIN + ply;
    }
    if (depth <= 0 || ply >= MAX_PLY) {
        return evaluate(p);
    }
    int best = -INF;
    for (int pass = 0; pass < 2; pass++) {          /* (the takes first: they cut the search most) */
        for (int i = 0; i < n; i++) {
            if ((m[i].take >= 0) != (pass == 0)) {
                continue;
            }
            morris_pos_t q = *p;
            morris_apply(&q, &m[i]);
            const int s = -negamax(&q, st, depth - 1, ply + 1, -beta, -alpha);
            if (st->stopped) {
                return 0;
            }
            if (s > best) {
                best = s;
            }
            if (s > alpha) {
                alpha = s;
            }
            if (alpha >= beta) {
                return best;
            }
        }
    }
    return best;
}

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

/**
 * @brief Each root move's score at a depth (the best first in m afterwards: the next depth looks at it first).
 * @param[in] p  the position
 * @param[in,out] m  the moves (reordered: best first)
 * @param[in] n  how many
 * @param[in,out] st  the search's state
 * @param[in] depth  moves to look
 * @param[out] score  each move's score (in m's new order)
 * @return false if the budget ran out (nothing changed)
 */
static bool root(const morris_pos_t *p, morris_move_t *m, int n, search_t *st, int depth, int *score)
{
    int *sc = malloc(sizeof(int) * (size_t)n), best = -INF;
    if (!sc) {
        return false;
    }
    for (int i = 0; i < n; i++) {
        /* (each against the best so far, less one: a move as good is
                                                     * told apart for the choice, a worse one only bounded) */
        morris_pos_t q = *p;
        morris_apply(&q, &m[i]);
        sc[i] = -negamax(&q, st, depth - 1, 1, -INF, best > -INF ? -(best - 1) : INF);
        if (st->stopped) {
            free(sc);
            return false;
        }
        best = sc[i] > best ? sc[i] : best;
    }
    for (int i = 1; i < n; i++) {               /* best first (insertion sort, stable) */
        const morris_move_t mv = m[i];
        const int s = sc[i];
        int j = i;
        for (; j > 0 && sc[j - 1] < s; j--) {
            m[j] = m[j - 1];
            sc[j] = sc[j - 1];
        }
        m[j] = mv;
        sc[j] = s;
    }
    memcpy(score, sc, sizeof(int) * (size_t)n);
    free(sc);
    return true;
}

/* (documented in morris_core.h) */
bool morris_best_move(const morris_pos_t *p, morris_level_t level, uint32_t seed, morris_move_t *best,
                      uint32_t *nodes)
{
    search_t st = {0};
    st.buf = malloc(sizeof(*st.buf) * (MAX_PLY + 2));   /* (each ply's moves) */
    int *score = malloc(sizeof(int) * MORRIS_MAX_MOVES), *sc = malloc(sizeof(int) * MORRIS_MAX_MOVES);
    morris_move_t *m = malloc(sizeof(morris_move_t) * MORRIS_MAX_MOVES);
    bool ok = false;
    if (nodes) {
        *nodes = 0;
    }
    if (!st.buf || !score || !sc || !m) {
        goto out;
    }
    const int n = morris_moves(p, m);
    uint32_t s = seed | 1u;
    if (!n) {
        goto out;
    }
    ok = true;
    if (n == 1) {
        *best = m[0];
        goto out;
    }
    for (int i = n - 1; i > 0; i--) {           /* (an unbiased start for the ties: the moves shuffled) */
        const int j = (int)(rnd(&s) % (uint32_t)(i + 1));
        const morris_move_t t = m[i];
        m[i] = m[j];
        m[j] = t;
    }
    if (level == MORRIS_EASY && rnd(&s) % 100 < EASY_SLIP) {
        *best = m[rnd(&s) % (uint32_t)n];
        goto out;
    }
    if (level != MORRIS_EASY) {                 /* (deeper while the budget lasts; Medium no deeper than its depth) */
        st.budget = level == MORRIS_HARD ? HARD_NODES : MEDIUM_NODES;
        bool any = false;
        for (int depth = 2; depth <= (level == MORRIS_HARD ? MAX_PLY : MEDIUM_DEPTH); depth++) {
            if (!root(p, m, n, &st, depth, sc)) {
                break;
            }
            memcpy(score, sc, sizeof(int) * (size_t)n);
            any = true;
            if (score[0] > WIN - MAX_PLY || score[0] < -WIN + MAX_PLY) {
                break;                          /* (a forced win or loss found: no need to look deeper) */
            }
        }
        if (!any) {                             /* (not even depth 2: one move ahead) */
            st.budget = 0;
            st.stopped = false;
            root(p, m, n, &st, 1, score);
        }
    } else {
        root(p, m, n, &st, EASY_DEPTH, score);
    }
    int ties = 1;
    while (ties < n && score[ties] == score[0]) {
        ties++;
    }
    *best = m[rnd(&s) % (uint32_t)ties];
out:
    if (nodes) {
        *nodes = st.nodes;
    }
    free(st.buf);
    free(score);
    free(sc);
    free(m);
    return ok;
}
