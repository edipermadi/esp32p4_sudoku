/**
 * @file checkers_core.c
 * @ingroup checkers_core
 * @brief Checkers without LVGL: the 32 dark squares as bits, the moves (forced captures, multi-jumps, crowning),
 *        and an alpha-beta search for the board's moves.
 */
#include "checkers_core.h"
#include <stdlib.h>
#include <string.h>

#define WIN        100000               /**< a won position's score (less the plies it took) */
#define INF        (WIN + 1000)         /**< more than any score */
#define MAN        100                  /**< a man's worth */
#define KING       150                  /**< a king's */
#define MAX_PLY    48                   /**< no line goes deeper (captures included) */
#define EASY_DEPTH 2                    /**< Easy's look ahead, moves */
#define MEDIUM_DEPTH 6                  /**< Medium's */
#define HARD_NODES 100000u              /**< Hard's budget, positions (about a second on the board) */
#define EASY_SLIP  25                   /**< Easy's chance of a random move, % */

static int8_t s_nb[CHECKERS_SQ][4];     /**< each square's diagonal neighbours: up-left, up-right, down-left,
                                         * down-right (-1: off the board) */
static bool s_ready;                    /**< s_nb made */

/** @brief The search's state. */
typedef struct {
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< stop past this many (0: no limit) */
    bool stopped;                       /**< the budget ran out: this depth's result is thrown away */
    checkers_move_t (*buf)[CHECKERS_MAX_MOVES];   /**< each ply's moves (malloc: kept off the task's stack) */
} search_t;

/** @brief Makes the neighbour table (once). */
static void tables(void)
{
    if (s_ready) {
        return;
    }
    static const int DX[4] = {-1, 1, -1, 1}, DY[4] = {1, 1, -1, -1};
    for (int sq = 0; sq < CHECKERS_SQ; sq++) {
        int x, y;
        checkers_xy(sq, &x, &y);
        for (int d = 0; d < 4; d++) {
            s_nb[sq][d] = (int8_t)checkers_sq(x + DX[d], y + DY[d]);
        }
    }
    s_ready = true;
}

/**
 * @brief A square's bit.
 * @param[in] sq  the square
 * @return its bit
 */
static uint32_t bit(int sq)
{
    return 1u << sq;
}

/**
 * @brief Bits set.
 * @param[in] x  the bits
 * @return how many
 */
static int count(uint32_t x)
{
    int n = 0;
    for (; x; x &= x - 1) {
        n++;
    }
    return n;
}

/* (documented in checkers_core.h) */
void checkers_xy(int sq, int *x, int *y)
{
    *y = sq / 4;
    *x = 2 * (sq % 4) + (*y & 1);
}

/* (documented in checkers_core.h) */
int checkers_sq(int x, int y)
{
    if (x < 0 || y < 0 || x > 7 || y > 7 || ((x + y) & 1)) {
        return -1;
    }
    return y * 4 + x / 2;
}

/* (documented in checkers_core.h) */
void checkers_start(checkers_pos_t *p)
{
    tables();
    memset(p, 0, sizeof(*p));
    p->man[0] = 0x00000FFFu;            /* rows 0-2 */
    p->man[1] = 0xFFF00000u;            /* rows 5-7 */
}

/* (documented in checkers_core.h) */
void checkers_init(checkers_t *g, int first)
{
    memset(g, 0, sizeof(*g));
    checkers_start(&g->pos);
    g->pos.turn = (uint8_t)(first & 1);
}

/* (documented in checkers_core.h) */
int checkers_at(const checkers_pos_t *p, int sq)
{
    const uint32_t b = bit(sq);
    return p->man[0] & b ? 1 : p->king[0] & b ? 2 : p->man[1] & b ? 3 : p->king[1] & b ? 4 : 0;
}

/**
 * @brief A square is on a side's far row (where its men are crowned).
 * @param[in] side  0 red, 1 white
 * @param[in] sq  the square
 * @return true if so
 */
static bool is_far_row(int side, int sq)
{
    return side ? sq < 4 : sq >= CHECKERS_SQ - 4;
}

/**
 * @brief The jumps on from a square, each finished sequence added to the list.
 * @param[in] p  the position
 * @param[in] occ  the squares taken (the mover lifted off its own; the captured stay till the move ends)
 * @param[in] king  the mover is a king
 * @param[in] cur  the move so far
 * @param[out] out  the list
 * @param[in,out] n  its length
 */
static void jumps(const checkers_pos_t *p, uint32_t occ, bool king, const checkers_move_t *cur,
                  checkers_move_t *out, int *n)
{
    const int side = p->turn, at = cur->n ? cur->path[cur->n - 1] : cur->from;
    const uint32_t enemy = p->man[side ^ 1] | p->king[side ^ 1];
    bool more = false;
    for (int d = 0; d < 4; d++) {
        if (!king && (side ? d < 2 : d >= 2)) {
            continue;                           /* (a man: forward only) */
        }
        const int a = s_nb[at][d], b = a < 0 ? -1 : s_nb[a][d];
        if (b < 0 || !(enemy & bit(a)) || (cur->caps & bit(a)) || (occ & bit(b)) || cur->n >= CHECKERS_MAX_PATH) {
            continue;
        }
        more = true;
        checkers_move_t next = *cur;
        next.path[next.n++] = (uint8_t)b;
        next.caps |= bit(a);
        if (!king && is_far_row(side, b)) {     /* crowned: the move ends */
            next.crowned = true;
            if (*n < CHECKERS_MAX_MOVES) {
                out[(*n)++] = next;
            }
        } else {
            jumps(p, occ, king, &next, out, n);
        }
    }
    if (!more && cur->n && *n < CHECKERS_MAX_MOVES) {
        out[(*n)++] = *cur;
    }
}

/* (documented in checkers_core.h) */
int checkers_moves(const checkers_pos_t *p, checkers_move_t *out)
{
    tables();
    const int side = p->turn;
    const uint32_t mine = p->man[side] | p->king[side];
    const uint32_t all = mine | p->man[side ^ 1] | p->king[side ^ 1];
    int n = 0;
    for (int sq = 0; sq < CHECKERS_SQ; sq++) {  /* captures first: if any, nothing else */
        if (mine & bit(sq)) {
            checkers_move_t m = {.from = (uint8_t)sq};
            jumps(p, all & ~bit(sq), (p->king[side] & bit(sq)) != 0, &m, out, &n);
        }
    }
    if (n) {
        return n;
    }
    for (int sq = 0; sq < CHECKERS_SQ; sq++) {
        if (!(mine & bit(sq))) {
            continue;
        }
        const bool king = (p->king[side] & bit(sq)) != 0;
        for (int d = 0; d < 4; d++) {
            if (!king && (side ? d < 2 : d >= 2)) {
                continue;
            }
            const int to = s_nb[sq][d];
            if (to < 0 || (all & bit(to)) || n >= CHECKERS_MAX_MOVES) {
                continue;
            }
            checkers_move_t m = {.from = (uint8_t)sq, .n = 1};
            m.path[0] = (uint8_t)to;
            m.crowned = !king && is_far_row(side, to);
            out[n++] = m;
        }
    }
    return n;
}

/* (documented in checkers_core.h) */
void checkers_apply(checkers_pos_t *p, const checkers_move_t *m)
{
    const int side = p->turn, to = m->path[m->n - 1];
    const bool king = (p->king[side] & bit(m->from)) != 0;
    p->man[side] &= ~bit(m->from);
    p->king[side] &= ~bit(m->from);
    if (king || m->crowned) {
        p->king[side] |= bit(to);
    } else {
        p->man[side] |= bit(to);
    }
    p->man[side ^ 1] &= ~m->caps;
    p->king[side ^ 1] &= ~m->caps;
    p->quiet = (uint8_t)(m->caps || !king ? 0 : p->quiet + 1);
    p->turn ^= 1;
}

/* (documented in checkers_core.h) */
int checkers_result(const checkers_pos_t *p)
{
    checkers_move_t m[CHECKERS_MAX_MOVES];
    if (!checkers_moves(p, m)) {
        return p->turn ^ 1;
    }
    return p->quiet >= CHECKERS_QUIET ? 2 : -1;
}

/* (documented in checkers_core.h) */
void checkers_play(checkers_t *g, const checkers_move_t *m)
{
    if (g->moves < CHECKERS_HIST) {
        g->hist[g->moves] = g->pos;
    } else {                                    /* (the oldest forgotten) */
        memmove(g->hist, g->hist + 1, sizeof(g->hist) - sizeof(g->hist[0]));
        g->hist[CHECKERS_HIST - 1] = g->pos;
    }
    checkers_apply(&g->pos, m);
    g->last = *m;
    g->moves++;
}

/* (documented in checkers_core.h) */
bool checkers_undo(checkers_t *g)
{
    const int kept = g->moves < CHECKERS_HIST ? g->moves : CHECKERS_HIST;
    if (!kept) {
        return false;
    }
    if (g->moves <= CHECKERS_HIST) {
        g->pos = g->hist[g->moves - 1];
    } else {
        g->pos = g->hist[CHECKERS_HIST - 1];
        memmove(g->hist + 1, g->hist, sizeof(g->hist) - sizeof(g->hist[0]));   /* (one fewer can be undone) */
    }
    g->moves--;
    g->last.n = 0;
    return true;
}

/**
 * @brief A side's pieces' worth: material, men further on, the back row kept, the middle held.
 * @param[in] p  the position
 * @param[in] side  0 red, 1 white
 * @return the score
 */
static int side_score(const checkers_pos_t *p, int side)
{
    int s = count(p->man[side]) * MAN + count(p->king[side]) * KING;
    for (uint32_t m = p->man[side]; m; m &= m - 1) {
        const int sq = __builtin_ctz(m), row = sq / 4, ahead = side ? 7 - row : row;
        s += ahead * 4;                             /* (on toward the crown) */
        if (ahead == 0 && (sq % 4 == 1 || sq % 4 == 2)) {
            s += 8;                                 /* (the back row's guards) */
        }
    }
    for (uint32_t k = p->king[side]; k; k &= k - 1) {
        int x, y;
        checkers_xy(__builtin_ctz(k), &x, &y);
        s += 12 - 2 * ((x < 4 ? 3 - x : x - 4) + (y < 4 ? 3 - y : y - 4));   /* (a king in the middle) */
    }
    return s;
}

/**
 * @brief The position from the side to move's point of view (ahead: trading down is worth more).
 * @param[in] p  the position
 * @return the score
 */
static int evaluate(const checkers_pos_t *p)
{
    const int me = side_score(p, p->turn), you = side_score(p, p->turn ^ 1);
    const int pieces = count(p->man[0] | p->man[1] | p->king[0] | p->king[1]);
    return (me - you) * (24 + 24) / (24 + pieces);   /* (the same lead counts more with fewer pieces left) */
}

/**
 * @brief Negamax with alpha-beta; captures are searched on past the depth (they're forced anyway).
 * @param[in] p  the position
 * @param[in,out] st  the search's state
 * @param[in] depth  moves left to look
 * @param[in] ply  moves from the root
 * @param[in] alpha  the window
 * @param[in] beta  ...
 * @return the score, for the side to move
 */
static int negamax(const checkers_pos_t *p, search_t *st, int depth, int ply, int alpha, int beta)
{
    st->nodes++;
    if (st->budget && st->nodes > st->budget) {
        st->stopped = true;
        return 0;
    }
    if (p->quiet >= CHECKERS_QUIET) {
        return 0;
    }
    checkers_move_t *m = st->buf[ply];
    const int n = checkers_moves(p, m);
    if (!n) {
        return -WIN + ply;
    }
    if ((depth <= 0 && !m[0].caps) || ply >= MAX_PLY) {
        return evaluate(p);
    }
    int best = -INF;
    for (int i = 0; i < n; i++) {
        checkers_pos_t q = *p;
        checkers_apply(&q, &m[i]);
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
            break;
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
static bool root(const checkers_pos_t *p, checkers_move_t *m, int n, search_t *st, int depth, int *score)
{
    int sc[CHECKERS_MAX_MOVES], best = -INF;
    for (int i = 0; i < n; i++) {
        /* (each against the best so far, less one: a move as good is told
                                                     * apart for the choice, a worse one only bounded) */
        checkers_pos_t q = *p;
        checkers_apply(&q, &m[i]);
        sc[i] = -negamax(&q, st, depth - 1, 1, -INF, best > -INF ? -(best - 1) : INF);
        if (st->stopped) {
            return false;
        }
        best = sc[i] > best ? sc[i] : best;
    }
    for (int i = 1; i < n; i++) {               /* best first (insertion sort, stable) */
        const checkers_move_t mv = m[i];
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
    return true;
}

/* (documented in checkers_core.h) */
bool checkers_best_move(const checkers_pos_t *p, checkers_level_t level, uint32_t seed, checkers_move_t *best,
                        uint32_t *nodes)
{
    checkers_move_t m[CHECKERS_MAX_MOVES];
    int score[CHECKERS_MAX_MOVES];
    const int n = checkers_moves(p, m);
    uint32_t s = seed | 1u;
    if (nodes) {
        *nodes = 0;
    }
    if (!n) {
        return false;
    }
    if (n == 1) {
        *best = m[0];
        return true;
    }
    for (int k = 0; k < 4; k++) {               /* (an unbiased start for the ties: the moves shuffled) */
        for (int i = n - 1; i > 0; i--) {
            const int j = (int)(rnd(&s) % (uint32_t)(i + 1));
            const checkers_move_t t = m[i];
            m[i] = m[j];
            m[j] = t;
        }
    }
    search_t st = {0};
    if (level == CHECKERS_EASY && rnd(&s) % 100 < EASY_SLIP) {
        *best = m[rnd(&s) % (uint32_t)n];
        return true;
    }
    st.buf = malloc(sizeof(*st.buf) * (MAX_PLY + 1));
    if (!st.buf) {                              /* (no memory: the first move) */
        *best = m[0];
        return true;
    }
    if (level == CHECKERS_HARD) {
        st.budget = HARD_NODES;
        int sc[CHECKERS_MAX_MOVES];
        bool any = false;
        for (int depth = 2; depth <= MAX_PLY; depth++) {
            if (!root(p, m, n, &st, depth, sc)) {
                break;
            }
            memcpy(score, sc, sizeof(sc));
            any = true;
            if (score[0] > WIN - MAX_PLY || score[0] < -WIN + MAX_PLY) {
                break;                          /* (a forced win or loss found: no need to look deeper) */
            }
        }
        if (!any) {                             /* (not even depth 2: the first move found) */
            st.budget = 0;
            st.stopped = false;
            root(p, m, n, &st, 1, score);
        }
    } else {
        root(p, m, n, &st, level == CHECKERS_EASY ? EASY_DEPTH : MEDIUM_DEPTH, score);
    }
    int ties = 1;
    while (ties < n && score[ties] == score[0]) {
        ties++;
    }
    *best = m[rnd(&s) % (uint32_t)ties];
    free(st.buf);
    if (nodes) {
        *nodes = st.nodes;
    }
    return true;
}
