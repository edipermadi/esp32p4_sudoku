/**
 * @file four_core.c
 * @ingroup four_core
 * @brief Four in a row without LVGL: bitboards, the rules, and a negamax search for the board's moves.
 */
#include "four_core.h"
#include <string.h>

#define H        (FOUR_ROWS + 1)        /**< bits per column: the rows and an empty one on top */
#define WINDOWS  69                     /**< the board's lines of four: 24 across, 21 up, 12 + 12 slanted */
#define WIN      100000                 /**< a won position's score (less the discs it took) */
#define INF      (WIN + 1000)           /**< more than any score */
#define HARD_NODES   120000u            /**< Hard's budget, positions (about 1 s on the board) */
#define MAX_DEPTH    FOUR_CELLS         /**< no search goes deeper than the board is big */

/** the order columns are tried in: the centre first, where most lines go through (and pruning works best) */
static const uint8_t ORDER[FOUR_COLS] = {3, 2, 4, 1, 5, 0, 6};

static uint64_t s_window[WINDOWS];      /**< each line of four's bits (windows_init) */
static uint64_t s_center;               /**< the centre column's bits */

/** @brief The search's state (one search at a time). */
typedef struct {
    uint32_t nodes;                     /**< positions looked at */
    uint32_t budget;                    /**< stop past this many (0: none) */
    bool out;                           /**< the budget ran out: this depth's scores don't count */
} search_t;

/**
 * @brief A cell's bit.
 * @param[in] col  the column
 * @param[in] row  the row
 * @return its bit
 */
static uint64_t bit(int col, int row)
{
    return 1ULL << (col * H + row);
}

/**
 * @brief Counts a board's bits (no popcount instruction on the board's RISC-V).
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
 * @brief Fills s_window and s_center (the same every time: calling it twice does no harm).
 */
static void windows_init(void)
{
    static const int8_t DIR[4][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}};   /* across, up, slanted up and down */
    int n = 0;
    for (int d = 0; d < 4; d++) {
        for (int c = 0; c < FOUR_COLS; c++) {
            for (int r = 0; r < FOUR_ROWS; r++) {
                const int ec = c + 3 * DIR[d][0], er = r + 3 * DIR[d][1];
                if (ec < 0 || ec >= FOUR_COLS || er < 0 || er >= FOUR_ROWS) {
                    continue;
                }
                uint64_t w = 0;
                for (int k = 0; k < 4; k++) {
                    w |= bit(c + k * DIR[d][0], r + k * DIR[d][1]);
                }
                s_window[n++] = w;
            }
        }
    }
    s_center = 0;
    for (int r = 0; r < FOUR_ROWS; r++) {
        s_center |= bit(FOUR_COLS / 2, r);
    }
}

/**
 * @brief Four in a line anywhere among a player's discs.
 * @param[in] p  the discs
 * @return true if so
 */
static bool won(uint64_t p)
{
    static const int SHIFT[4] = {H, 1, H + 1, H - 1};    /* across, up, slanted up, slanted down */
    for (int i = 0; i < 4; i++) {
        const uint64_t m = p & (p >> SHIFT[i]);
        if (m & (m >> (2 * SHIFT[i]))) {
            return true;
        }
    }
    return false;
}

/* (documented in four_core.h) */
void four_init(four_t *g, int first)
{
    windows_init();
    memset(g, 0, sizeof(*g));
    g->first = (uint8_t)(first & 1);
}

/* (documented in four_core.h) */
int four_turn(const four_t *g)
{
    return (g->moves + g->first) & 1;
}

/* (documented in four_core.h) */
int four_result(const four_t *g)
{
    if (won(g->disc[0])) {
        return 0;
    }
    if (won(g->disc[1])) {
        return 1;
    }
    return g->moves == FOUR_CELLS ? 2 : -1;
}

/* (documented in four_core.h) */
bool is_four_playable(const four_t *g, int col)
{
    return col >= 0 && col < FOUR_COLS && g->height[col] < FOUR_ROWS && four_result(g) < 0;
}

/**
 * @brief Drops a disc with no checks (the search's own move).
 * @param[in,out] g  the game
 * @param[in] col  a column that isn't full
 */
static void drop(four_t *g, int col)
{
    g->disc[four_turn(g)] |= bit(col, g->height[col]);
    g->height[col]++;
    g->hist[g->moves++] = (uint8_t)col;
}

/**
 * @brief Takes the last disc back with no checks.
 * @param[in,out] g  the game (with a disc on it)
 */
static void lift(four_t *g)
{
    const int col = g->hist[--g->moves];
    g->hist[g->moves] = 0;
    g->height[col]--;
    g->disc[four_turn(g)] &= ~bit(col, g->height[col]);
}

/* (documented in four_core.h) */
int four_play(four_t *g, int col)
{
    if (!is_four_playable(g, col)) {
        return -1;
    }
    drop(g, col);
    return g->height[col] - 1;
}

/* (documented in four_core.h) */
int four_undo(four_t *g)
{
    if (!g->moves) {
        return -1;
    }
    const int col = g->hist[g->moves - 1];
    lift(g);
    return col;
}

/* (documented in four_core.h) */
int four_cell(const four_t *g, int col, int row)
{
    const uint64_t b = bit(col, row);
    return g->disc[0] & b ? 0 : g->disc[1] & b ? 1 : -1;
}

/* (documented in four_core.h) */
bool is_four_win_cell(const four_t *g, int col, int row)
{
    const int w = four_result(g);
    if (w != 0 && w != 1) {
        return false;
    }
    windows_init();
    const uint64_t b = bit(col, row);
    for (int i = 0; i < WINDOWS; i++) {
        if ((s_window[i] & b) && (s_window[i] & g->disc[w]) == s_window[i]) {
            return true;
        }
    }
    return false;
}

/**
 * @brief A position's worth to the player to move, where the search stops: each line of four still open to
 *        one side only counts for it, more the fuller it is; discs in the centre column count a little.
 * @param[in] g  the game
 * @return the score (well under WIN)
 */
static int evaluate(const four_t *g)
{
    static const int WEIGHT[4] = {0, 1, 5, 25};          /* a line with 0..3 of one side's discs */
    const int me = four_turn(g);
    const uint64_t a = g->disc[me], b = g->disc[me ^ 1];
    int s = 3 * (count(a & s_center) - count(b & s_center));
    for (int i = 0; i < WINDOWS; i++) {
        const uint64_t w = s_window[i];
        const bool has_a = (w & a) != 0, has_b = (w & b) != 0;
        if (has_a && !has_b) {
            s += WEIGHT[count(w & a)];
        } else if (has_b && !has_a) {
            s -= WEIGHT[count(w & b)];
        }
    }
    return s;
}

/**
 * @brief The position's score for the player to move, depth moves ahead (negamax, alpha-beta).
 * @param[in,out] g  the game (left as it was)
 * @param[in,out] st  the search's counters
 * @param[in] depth  moves still to look at
 * @param[in] alpha  the least score that matters
 * @param[in] beta  the most score that matters
 * @return the score: WIN less the discs a win takes, minus that for a loss, 0 a draw, else evaluate()
 */
static int negamax(four_t *g, search_t *st, int depth, int alpha, int beta)
{
    st->nodes++;
    if (st->budget && st->nodes > st->budget) {
        st->out = true;
        return 0;
    }
    if (g->moves == FOUR_CELLS) {
        return 0;
    }
    const int me = four_turn(g);
    for (int i = 0; i < FOUR_COLS; i++) {                /* a win now: nothing to search */
        const int c = ORDER[i];
        if (g->height[c] < FOUR_ROWS && won(g->disc[me] | bit(c, g->height[c]))) {
            return WIN - (g->moves + 1);
        }
    }
    if (depth <= 0) {
        return evaluate(g);
    }
    int best = -INF;
    for (int i = 0; i < FOUR_COLS && !st->out; i++) {
        const int c = ORDER[i];
        if (g->height[c] >= FOUR_ROWS) {
            continue;
        }
        drop(g, c);
        const int s = -negamax(g, st, depth - 1, -beta, -alpha);
        lift(g);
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
 * @brief Every move's score at one depth (the moves worse than the best only as bounds: they're cut short).
 * @param[in,out] g  the game (left as it was)
 * @param[in,out] st  the search's counters
 * @param[in] depth  moves ahead, the root's own included
 * @param[in] slack  how much worse than the best a move may be and still get its exact score
 * @param[out] score  each column's score (-INF: not playable)
 */
static void root_scores(four_t *g, search_t *st, int depth, int slack, int *score)
{
    int best = -INF;
    for (int i = 0; i < FOUR_COLS; i++) {
        const int c = ORDER[i];
        score[c] = -INF;
        if (g->height[c] >= FOUR_ROWS || st->out) {
            continue;
        }
        drop(g, c);
        score[c] = won(g->disc[four_turn(g) ^ 1]) ? WIN - g->moves
                   : -negamax(g, st, depth - 1, -INF, -(best - slack - 1 > -INF ? best - slack - 1 : -INF));
        lift(g);
        if (score[c] > best) {
            best = score[c];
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
 * @param[in] score  each column's score (-INF: not playable)
 * @param[in] slack  how far below the best still counts
 * @param[in,out] seed  the random state
 * @return the column, or -1 (none playable)
 */
static int pick(const int *score, int slack, uint32_t *seed)
{
    int best = -INF, n = 0, cand[FOUR_COLS];
    for (int c = 0; c < FOUR_COLS; c++) {
        best = score[c] > best ? score[c] : best;
    }
    if (best == -INF) {
        return -1;
    }
    for (int i = 0; i < FOUR_COLS; i++) {
        if (score[ORDER[i]] > -INF && score[ORDER[i]] >= best - slack) {
            cand[n++] = ORDER[i];
        }
    }
    return cand[rnd(seed) % n];
}

/* (documented in four_core.h) */
int four_best_move(const four_t *g0, four_level_t level, uint32_t seed, uint32_t *nodes)
{
    windows_init();
    if (nodes) {
        *nodes = 0;
    }
    if (four_result(g0) >= 0) {
        return -1;
    }
    four_t g = *g0;
    search_t st = {0};
    int score[FOUR_COLS];
    seed = seed ? seed : 0x9E3779B9u;
    int col;
    if (level == FOUR_EASY) {
        /* its own move only, a third of the time (a threat of yours unseen); the move and your answer otherwise;
         * and any move near the best */
        root_scores(&g, &st, rnd(&seed) % 3 == 0 ? 1 : 2, 8, score);
        col = pick(score, 8, &seed);
    } else if (level == FOUR_MEDIUM) {
        root_scores(&g, &st, 4, 0, score);
        col = pick(score, 0, &seed);
    } else {
        int done[FOUR_COLS];                    /* the last depth searched to the end */
        root_scores(&g, &st, 1, 0, done);
        st.budget = HARD_NODES;
        for (int d = 2; d <= MAX_DEPTH - g.moves; d++) {
            root_scores(&g, &st, d, 0, score);
            if (st.out) {
                break;
            }
            memcpy(done, score, sizeof(done));
            int best = -INF;
            for (int c = 0; c < FOUR_COLS; c++) {
                best = score[c] > best ? score[c] : best;
            }
            if (best > WIN - 100 || best < -(WIN - 100)) {
                break;                          /* a win, or every move loses: deeper changes nothing */
            }
        }
        col = pick(done, 0, &seed);
    }
    if (nodes) {
        *nodes = st.nodes;
    }
    return col;
}
