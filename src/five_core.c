/**
 * @file five_core.c
 * @ingroup five_core
 * @brief Five in a row without LVGL: the rules, the window score kept as stones go down, the board's player
 *        (a search for a win by fours; negamax with alpha-beta among the best few moves, fours answered past
 *        the depth).
 */
#include "five_core.h"
#include <string.h>

#define N          FIVE_N               /**< the side */
#define PAD        4                    /**< a search's board: this many points off the board around it ... */
#define S          (N + 2 * PAD)        /**< ... so a row of it is this long */
#define PCELLS     (S * S)              /**< ... and it has this many points */
#define C_BLACK    1                    /**< a search's point: a black stone (C_WHITE, C_OFF: a five-point window */
#define C_WHITE    8                    /**< sums its points to black + 8 * white + 64 * off the board) */
#define C_OFF      64                   /**< off the board */
#define WIN        10000000             /**< a five's score (less the moves it takes) */
#define INF        0x3FFFFFFF           /**< more than any score */
#define MAX_PLY    28                   /**< the deepest a search goes (the forced blocks past the depth included) */
#define KEEP       12                   /**< the moves tried at a turn, at most (the most promising) */
#define KEEP_DEEP  8                    /**< ... further down (two moves from the depth's end, or more) */
#define MEDIUM_DEPTH 3                  /**< Medium's moves ahead */
#define HARD_MAX_DEPTH 10               /**< Hard's deepest */
#ifndef HARD_NODES
#define HARD_NODES 12000u               /**< Hard's node budget (about a second on the board) */
#endif
#define VCF_PLY    18                   /**< a win by fours: this many moves at most (both sides') */
#ifndef VCF_NODES
#define VCF_NODES  3000u                /**< ... and this many positions */
#endif

/** the four directions: across, down, down-right, down-left */
static const int8_t DR[4] = {0, 1, 1, 1};
static const int8_t DC[4] = {1, 0, 1, -1};
/** ... as steps on a search's board */
static const int16_t STEP[4] = {1, S, S + 1, S - 1};

/** a window's worth to the colour that has it alone, by its stones (5: a five) */
static const int32_t W[6] = {0, 1, 12, 150, 2500, 100000};

/** @brief A position being searched: the board (with PAD points off it all round, so the windows near the
 *         edge need no bounds checks) and what's kept up to date with it. */
typedef struct {
    uint8_t cell[PCELLS];               /**< 0 empty, C_BLACK, C_WHITE or C_OFF */
    uint8_t near[PCELLS];               /**< stones within two points (across, up or slanted) */
    int32_t score;                      /**< every window's worth: black's plus, white's minus */
    int16_t fours[2];                   /**< windows of four of a colour and an empty point: its five next move */
    int moves;                          /**< stones on the board */
    int turn;                           /**< who's to move: 0 black, 1 white */
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< ... at most (0: no limit) */
    bool out;                           /**< the budget ran out: the search's result doesn't count */
} pos_t;

/** @brief A move tried, and how promising it looks. */
typedef struct {
    int16_t cell;                       /**< the point */
    int32_t order;                      /**< the most promising first */
} cand_t;

/* ---------------------------------------------------------------- the rules */

/**
 * @brief A point is on the board.
 * @param[in] r  its row
 * @param[in] c  its column
 * @return true if so
 */
static bool on_board(int r, int c)
{
    return r >= 0 && r < N && c >= 0 && c < N;
}

/**
 * @brief The stones of one colour in a line through a point, along a direction.
 * @param[in] cell  the board
 * @param[in] at  the point (a stone)
 * @param[in] d  the direction, 0..3
 * @param[out] back  gets how many of them lie before the point (against the direction)
 * @return how many, the point's own included
 */
static int run(const uint8_t *cell, int at, int d, int *back)
{
    const int v = cell[at], r = at / N, c = at % N;
    int k = 1, b = 0;
    for (int i = 1; on_board(r - i * DR[d], c - i * DC[d]) && cell[(r - i * DR[d]) * N + c - i * DC[d]] == v; i++) {
        k++;
        b++;
    }
    for (int i = 1; on_board(r + i * DR[d], c + i * DC[d]) && cell[(r + i * DR[d]) * N + c + i * DC[d]] == v; i++) {
        k++;
    }
    *back = b;
    return k;
}

/* (documented in five_core.h) */
void five_init(five_t *g, int first)
{
    memset(g, 0, sizeof(*g));
    g->first = (uint8_t)(first & 1);
}

/* (documented in five_core.h) */
int five_turn(const five_t *g)
{
    return (g->moves + g->first) & 1;
}

/* (documented in five_core.h) */
int five_cell(const five_t *g, int cell)
{
    return g->cell[cell] - 1;
}

/* (documented in five_core.h) */
int five_result(const five_t *g)
{
    if (g->moves) {
        const int last = g->hist[g->moves - 1];
        int back;
        for (int d = 0; d < 4; d++) {
            if (run(g->cell, last, d, &back) >= 5) {
                return g->cell[last] - 1;
            }
        }
    }
    return g->moves == FIVE_CELLS ? 2 : -1;
}

/* (documented in five_core.h) */
bool is_five_playable(const five_t *g, int cell)
{
    return cell >= 0 && cell < FIVE_CELLS && !g->cell[cell] && five_result(g) < 0;
}

/* (documented in five_core.h) */
bool five_play(five_t *g, int cell)
{
    if (!is_five_playable(g, cell)) {
        return false;
    }
    g->cell[cell] = (uint8_t)(five_turn(g) + 1);
    g->hist[g->moves++] = (uint8_t)cell;
    return true;
}

/* (documented in five_core.h) */
int five_undo(five_t *g)
{
    if (!g->moves) {
        return -1;
    }
    const int cell = g->hist[--g->moves];
    g->cell[cell] = 0;
    return cell;
}

/* (documented in five_core.h) */
bool is_five_win_cell(const five_t *g, int cell)
{
    const int r = five_result(g);
    if (r < 0 || r > 1) {
        return false;
    }
    const int last = g->hist[g->moves - 1], lr = last / N, lc = last % N;
    for (int d = 0; d < 4; d++) {
        int back;
        const int k = run(g->cell, last, d, &back);
        for (int i = -back; k >= 5 && i < k - back; i++) {
            if ((lr + i * DR[d]) * N + lc + i * DC[d] == cell) {
                return true;
            }
        }
    }
    return false;
}

/* ---------------------------------------------------------------- the position's score */

/**
 * @brief A board point's place on a search's board.
 * @param[in] cell  0..FIVE_CELLS-1
 * @return its place
 */
static int pad(int cell)
{
    return (cell / N + PAD) * S + cell % N + PAD;
}

/**
 * @brief A search's board's place as a board point.
 * @param[in] at  the place (on the board)
 * @return 0..FIVE_CELLS-1
 */
static int unpad(int at)
{
    return (at / S - PAD) * N + at % S - PAD;
}

/** @brief Runs the statement after it for each place `at` on a search's board that is on the board. */
#define FOR_EACH_POINT(at) \
    for (int r_ = 0, at = PAD * S + PAD; r_ < N; r_++, at += 2 * PAD) \
        for (int c_ = 0; c_ < N; c_++, at++)

/**
 * @brief The windows through a point: their worth together, and how many are fours of each colour.
 * @param[in] p  the position
 * @param[in] at  the point
 * @param[out] sum  gets their worth (black's plus, white's minus)
 * @param[out] f  gets the fours, each colour's
 */
static void windows_at(const pos_t *p, int at, int32_t *sum, int *f)
{
    int32_t s = 0;
    int f0 = 0, f1 = 0;
    for (int d = 0; d < 4; d++) {
        const int st = STEP[d];
        const uint8_t *c = p->cell + at;
        int w = c[-4 * st] + c[-3 * st] + c[-2 * st] + c[-st] + c[0];
        for (int k = 0;; k++) {
            const int b = w & 7, wh = w >> 3;
            if (w < C_OFF && !(b && wh)) {
                s += b ? W[b] : -W[wh];
                f0 += b == 4;
                f1 += wh == 4;
            }
            if (k == 4) {
                break;
            }
            w += c[(k + 1) * st] - c[(k - 4) * st];
        }
    }
    *sum = s;
    f[0] = f0;
    f[1] = f1;
}

/**
 * @brief Puts a stone of the colour to move on a point, the score and fours brought up to date (unmake()
 *        takes it back, given what they were).
 * @param[in,out] p  the position
 * @param[in] at  the point (empty)
 */
static void make(pos_t *p, int at)
{
    int32_t before, after;
    int fb[2], fa[2];
    windows_at(p, at, &before, fb);
    p->cell[at] = p->turn ? C_WHITE : C_BLACK;
    windows_at(p, at, &after, fa);
    p->score += after - before;
    p->fours[0] = (int16_t)(p->fours[0] + fa[0] - fb[0]);
    p->fours[1] = (int16_t)(p->fours[1] + fa[1] - fb[1]);
    for (int r = -2; r <= 2; r++) {                 /* (within the padding: no checks) */
        uint8_t *nr = p->near + at + r * S;
        nr[-2]++, nr[-1]++, nr[0]++, nr[1]++, nr[2]++;
    }
    p->moves++;
    p->turn ^= 1;
}

/**
 * @brief Takes a stone back (make() undone).
 * @param[in,out] p  the position
 * @param[in] at  the point
 * @param[in] score  the score before it went down
 * @param[in] fours  the fours before
 */
static void unmake(pos_t *p, int at, int32_t score, const int16_t *fours)
{
    p->cell[at] = 0;
    p->score = score;
    p->fours[0] = fours[0];
    p->fours[1] = fours[1];
    for (int r = -2; r <= 2; r++) {
        uint8_t *nr = p->near + at + r * S;
        nr[-2]--, nr[-1]--, nr[0]--, nr[1]--, nr[2]--;
    }
    p->moves--;
    p->turn ^= 1;
}

/** @brief What a stone on an empty point would do (probe()). */
typedef struct {
    int32_t gain;                       /**< the score's change for the colour to move, its stone there */
    int32_t deny;                       /**< ... for the other colour, its stone there */
    bool five;                          /**< the colour to move makes five there */
    bool block;                         /**< the other colour would make five there */
    int fours;                          /**< fours the colour to move makes there */
} probe_t;

/**
 * @brief What a stone on an empty point would do, for the colour to move and for the other.
 * @param[in] p  the position
 * @param[in] at  the point (empty)
 * @param[out] o  gets it
 */
static void probe(const pos_t *p, int at, probe_t *o)
{
    const int me = p->turn;
    int32_t gain = 0, deny = 0;
    int fours = 0;
    bool five = false, block = false;
    for (int d = 0; d < 4; d++) {
        const int st = STEP[d];
        const uint8_t *c = p->cell + at;
        int w = c[-4 * st] + c[-3 * st] + c[-2 * st] + c[-st];
        for (int k = 0;; k++) {
            if (w < C_OFF) {
                const int b = w & 7, wh = w >> 3;
                const int mine = me ? wh : b, theirs = me ? b : wh;
                if (!theirs) {
                    gain += W[mine + 1] - W[mine];  /* (the point itself is empty: mine <= 4) */
                    deny += W[mine];                /* (their stone there kills it) */
                    five |= mine == 4;
                    fours += mine == 3;
                }
                if (!mine) {
                    gain += W[theirs];
                    deny += W[theirs + 1] - W[theirs];
                    block |= theirs == 4;
                }
            }
            if (k == 4) {
                break;
            }
            w += c[(k + 1) * st] - c[(k - 4) * st];
        }
    }
    o->gain = gain;
    o->deny = deny;
    o->five = five;
    o->block = block;
    o->fours = fours;
}

/**
 * @brief The score for the colour to move.
 * @param[in] p  the position
 * @return it
 */
static int32_t eval(const pos_t *p)
{
    return p->turn ? -p->score : p->score;
}

/**
 * @brief Keeps a move among the most promising (cand sorted, the best first).
 * @param[in,out] cand  the moves kept
 * @param[in,out] n  how many
 * @param[in] keep  at most
 * @param[in] cell  the move
 * @param[in] order  how promising
 */
static void keep_best(cand_t *cand, int *n, int keep, int cell, int32_t order)
{
    if (*n == keep && order <= cand[keep - 1].order) {
        return;
    }
    int i = *n < keep ? (*n)++ : keep - 1;
    for (; i > 0 && cand[i - 1].order < order; i--) {
        cand[i] = cand[i - 1];
    }
    cand[i].cell = (int16_t)cell;
    cand[i].order = order;
}

/**
 * @brief The moves worth trying, the most promising first: the empty points near a stone (the middle on an
 *        empty board); only the blocks when the other colour has a four.
 * @param[in] p  the position
 * @param[out] cand  gets them
 * @param[in] keep  at most this many
 * @param[out] blocks  gets the other colour's fives to block (0, 1, or 2: more than one, it can't be held)
 * @return how many
 */
static int moves_to_try(const pos_t *p, cand_t *cand, int keep, int *blocks)
{
    int n = 0;
    *blocks = 0;
    if (!p->moves) {
        cand[0].cell = (int16_t)pad((N / 2) * N + N / 2);
        cand[0].order = 0;
        return 1;
    }
    const bool forced = p->fours[p->turn ^ 1] > 0;
    FOR_EACH_POINT(at) {
        if (p->cell[at] || !p->near[at]) {
            continue;
        }
        probe_t o;
        probe(p, at, &o);
        if (forced) {
            if (o.block) {
                if (++*blocks > 1) {
                    return 0;
                }
                cand[0].cell = (int16_t)at;
                cand[0].order = 0;
                n = 1;
            }
            continue;
        }
        keep_best(cand, &n, keep, at, o.gain + o.deny);
    }
    return n;
}

/**
 * @brief The position's score for the colour to move, n moves ahead (negamax, alpha-beta), fours answered
 *        past the depth.
 * @param[in,out] p  the position (left as it was)
 * @param[in] depth  moves ahead
 * @param[in] ply  moves from the search's start
 * @param[in] alpha  the least score that matters
 * @param[in] beta  the most score that matters
 * @return the score: WIN less the moves a five takes, minus that for a loss, else eval()
 */
static int32_t negamax(pos_t *p, int depth, int ply, int32_t alpha, int32_t beta)
{
    p->nodes++;
    if (p->budget && p->nodes > p->budget) {
        p->out = true;
        return 0;
    }
    const int me = p->turn;
    if (p->fours[me]) {
        return WIN - (ply + 1);                     /* a five now */
    }
    if (p->moves == FIVE_CELLS) {
        return 0;
    }
    if ((depth <= 0 && !p->fours[me ^ 1]) || ply >= MAX_PLY) {
        return eval(p);
    }
    cand_t cand[KEEP];
    int blocks;
    const int n = moves_to_try(p, cand, depth > 2 ? KEEP : KEEP_DEEP, &blocks);
    if (blocks > 1 || (p->fours[me ^ 1] && !n)) {
        return -(WIN - (ply + 2));                  /* two fives to block: the other colour makes one */
    }
    int32_t best = -INF;
    for (int i = 0; i < n && !p->out; i++) {
        const int32_t score = p->score;
        const int16_t fours[2] = {p->fours[0], p->fours[1]};
        make(p, cand[i].cell);
        const int32_t s = -negamax(p, depth - 1, ply + 1, -beta, -alpha);
        unmake(p, cand[i].cell, score, fours);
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
    return n ? best : eval(p);
}

/**
 * @brief A point the colour to move makes five on, or the other colour would.
 * @param[in] p  the position
 * @param[in] theirs  false: the colour to move's five; true: the other colour's
 * @param[out] count  gets how many such points there are, up to 2 (NULL: the first is enough)
 * @return the (first) point, or -1
 */
static int five_point(const pos_t *p, bool theirs, int *count)
{
    int found = -1, k = 0;
    FOR_EACH_POINT(at) {
        if (p->cell[at] || !p->near[at]) {
            continue;
        }
        probe_t o;
        probe(p, at, &o);
        if (theirs ? o.block : o.five) {
            found = found < 0 ? at : found;
            if (!count || ++k > 1) {
                break;
            }
        }
    }
    if (count) {
        *count = k;
    }
    return found;
}

/**
 * @brief A win by fours alone for the colour to move: each of its moves a four, the other colour's answer
 *        the block, until a five (or two fours at once).
 * @param[in,out] p  the position (left as it was)
 * @param[in] ply  moves from the start
 * @param[out] first  gets the first move (at ply 0)
 * @return true if there is one
 */
static bool vcf(pos_t *p, int ply, int *first)
{
    p->nodes++;
    if (p->nodes > p->budget) {
        p->out = true;
        return false;
    }
    const int me = p->turn;
    if (p->fours[me]) {                             /* a five now */
        if (ply == 0) {
            *first = five_point(p, false, NULL);
        }
        return true;
    }
    if (p->fours[me ^ 1] || ply >= VCF_PLY) {
        return false;                               /* (a four of theirs to block: not by fours alone) */
    }
    FOR_EACH_POINT(at) {
        if (p->out) {
            break;
        }
        if (p->cell[at] || !p->near[at]) {
            continue;
        }
        probe_t o;
        probe(p, at, &o);
        if (!o.fours) {
            continue;
        }
        const int32_t score = p->score;
        const int16_t fours[2] = {p->fours[0], p->fours[1]};
        make(p, at);
        int blocks;                                 /* their answer: the block (two to block: a win) */
        const int block = five_point(p, true, &blocks);
        bool win = blocks > 1;
        if (blocks == 1) {
            const int32_t score2 = p->score;
            const int16_t fours2[2] = {p->fours[0], p->fours[1]};
            make(p, block);
            win = vcf(p, ply + 2, first);
            unmake(p, block, score2, fours2);
        }
        unmake(p, at, score, fours);
        if (win) {
            if (ply == 0) {
                *first = at;
            }
            return true;
        }
    }
    return false;
}

/* ---------------------------------------------------------------- the board's move */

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
 * @brief The root's moves searched to a depth: the best score, and one of the moves that have it, at random.
 * @param[in,out] p  the position (left as it was)
 * @param[in,out] cand  the moves (re-ordered: the best found first, for the next depth)
 * @param[in] n  how many
 * @param[in] depth  moves ahead, the root's own included
 * @param[in,out] seed  the random state
 * @param[out] move  gets the move
 * @return its score
 */
static int32_t root_search(pos_t *p, cand_t *cand, int n, int depth, uint32_t *seed, int *move)
{
    int32_t best = -INF;
    int ties = 0;
    *move = cand[0].cell;
    for (int i = 0; i < n && !p->out; i++) {
        const int32_t score = p->score;
        const int16_t fours[2] = {p->fours[0], p->fours[1]};
        make(p, cand[i].cell);
        const int32_t s = -negamax(p, depth - 1, 1, -INF, best > -INF ? -best + 1 : INF);
        unmake(p, cand[i].cell, score, fours);
        if (p->out) {
            break;
        }
        if (s > best) {
            best = s;
            ties = 1;
            *move = cand[i].cell;
            const cand_t c = cand[i];               /* (to the front) */
            memmove(cand + 1, cand, (size_t)i * sizeof(cand_t));
            cand[0] = c;
        } else if (s == best && rnd(seed) % (uint32_t)++ties == 0) {
            *move = cand[i].cell;
        }
    }
    return best;
}

/* (documented in five_core.h) */
int five_best_move(const five_t *g, five_level_t level, uint32_t seed, uint32_t *nodes)
{
    if (nodes) {
        *nodes = 0;
    }
    if (five_result(g) >= 0) {
        return -1;
    }
    seed = seed ? seed : 0x9E3779B9u;
    pos_t p;
    memset(&p, 0, sizeof(p));
    memset(p.cell, C_OFF, sizeof(p.cell));
    FOR_EACH_POINT(at) {
        p.cell[at] = 0;
    }
    for (int i = 0; i < g->moves; i++) {            /* (the stones in turn: make() keeps the score) */
        p.turn = g->cell[g->hist[i]] - 1;
        make(&p, pad(g->hist[i]));
    }
    p.turn = five_turn(g);
    if (!g->moves) {                                /* the first stone: the middle (Easy: near it) */
        const int mid = (N / 2) * N + N / 2;
        return level == FIVE_EASY ? mid + (int)(rnd(&seed) % 3) - 1 + N * ((int)(rnd(&seed) % 3) - 1) : mid;
    }
    cand_t cand[KEEP];
    int blocks, move = -1;
    if (p.fours[p.turn]) {                          /* a five now, at every level */
        return unpad(five_point(&p, false, NULL));
    }
    if (level == FIVE_EASY) {
        /* its own move only: one of the three most promising; their five blocked three times in four */
        int n = moves_to_try(&p, cand, 3, &blocks);
        if (p.fours[p.turn ^ 1] && (blocks > 1 || rnd(&seed) % 4 == 0)) {
            p.fours[p.turn ^ 1] = 0;                /* (the block unseen) */
            n = moves_to_try(&p, cand, 3, &blocks);
        }
        if (n == 0) {
            p.fours[p.turn ^ 1] = 0;
            n = moves_to_try(&p, cand, 3, &blocks);
        }
        move = n ? cand[rnd(&seed) % (uint32_t)n].cell : -1;
    } else {
        int n = moves_to_try(&p, cand, KEEP, &blocks);
        if (blocks > 1) {                           /* lost: block one of them anyway */
            move = five_point(&p, true, NULL);
        } else if (n == 1) {
            move = cand[0].cell;                    /* (the one block) */
        } else if (level == FIVE_MEDIUM) {
            root_search(&p, cand, n, MEDIUM_DEPTH, &seed, &move);
        } else {
            p.budget = VCF_NODES;
            if (!vcf(&p, 0, &move) || move < 0) {
                p.out = false;
                p.budget = p.nodes + HARD_NODES;
                root_search(&p, cand, n, 1, &seed, &move);  /* (a move whatever happens) */
                for (int d = 2; d <= HARD_MAX_DEPTH && !p.out; d++) {
                    int m;
                    const int32_t s = root_search(&p, cand, n, d, &seed, &m);
                    if (p.out) {
                        break;
                    }
                    move = m;
                    if (s > WIN - 100 || s < -(WIN - 100)) {
                        break;                      /* a win, or every move loses: deeper changes nothing */
                    }
                }
            }
        }
    }
    if (nodes) {
        *nodes = p.nodes;
    }
    return move < 0 ? -1 : unpad(move);
}
