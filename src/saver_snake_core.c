/**
 * @file saver_snake_core.c
 * @ingroup saver_snake_core
 * @brief The snake screen saver without LVGL: the Hamiltonian cycle, the safe shortcuts, the fruit.
 */
#include "saver_snake_core.h"
#include <stdlib.h>
#include <string.h>

static const int DX[4] = {1, 0, -1, 0}; /**< east, south, west, north */
static const int DY[4] = {0, 1, 0, -1};

/** @brief The tables, ~3 KB: from malloc while the saver runs (on the board PSRAM: internal RAM is kept for the
 *         generator's stacks; snake_free()) */
typedef struct {
    uint16_t ord[SNAKE_CELLS];          /**< each cell's place on the cycle */
    uint16_t cyc[SNAKE_CELLS];          /**< the cycle's cells in order */
    uint16_t body[SNAKE_CELLS];         /**< the snake's cells, a ring: body[(s_head_i - k) mod] k from the head */
    uint32_t id[SNAKE_CELLS];           /**< each cell's segment number (the step the head came in) */
    uint8_t links[SNAKE_CELLS];         /**< each cell's links to its neighbours in the snake */
    uint8_t occ[SNAKE_CELLS];           /**< 1: the snake is in the cell */
} mem_t;

static mem_t *M;                         /**< the tables (NULL: none yet, or freed) */
static int s_head_i;                     /**< the head's place in M->body */
static int s_len;                        /**< the snake's length */
static int s_dir;                        /**< the way the head went last */
static int s_fruit = -1;                 /**< the fruit's cell, -1: none */
static uint32_t s_fruit_kind;            /**< which fruit */
static uint32_t s_steps;                 /**< steps taken */
static uint32_t s_rng = 1;               /**< the random state */
static int s_dirty[6], s_ndirty;         /**< the cells the last step changed */

/**
 * @brief A small random number generator (xorshift32).
 * @return the next number
 */
static uint32_t rnd(void)
{
    s_rng ^= s_rng << 13;
    s_rng ^= s_rng >> 17;
    s_rng ^= s_rng << 5;
    return s_rng;
}

/**
 * @brief The cycle: along the top row east, then down the rows in a zigzag over columns 1..N-1, then back up
 *        column 0 (N even: the last row ends at column 1, next to column 0).
 */
static void make_cycle(void)
{
    int k = 0;
    for (int x = 0; x < SNAKE_N; x++) {
        M->cyc[k++] = (uint16_t)x;
    }
    for (int y = 1; y < SNAKE_N; y++) {
        for (int i = 0; i < SNAKE_N - 1; i++) {
            const int x = y & 1 ? SNAKE_N - 1 - i : 1 + i;
            M->cyc[k++] = (uint16_t)(y * SNAKE_N + x);
        }
    }
    for (int y = SNAKE_N - 1; y >= 1; y--) {
        M->cyc[k++] = (uint16_t)(y * SNAKE_N);
    }
    for (int i = 0; i < SNAKE_CELLS; i++) {
        M->ord[M->cyc[i]] = (uint16_t)i;
    }
}

/**
 * @brief How far b is after a along the cycle.
 * @param[in] a  a cell
 * @param[in] b  a cell
 * @return 0 .. SNAKE_CELLS - 1
 */
static int ahead(int a, int b)
{
    return (M->ord[b] - M->ord[a] + SNAKE_CELLS) % SNAKE_CELLS;
}

/**
 * @brief A cell changed this step (for the caller's redraw).
 * @param[in] c  the cell
 */
static void dirty(int c)
{
    if (c >= 0 && s_ndirty < 6) {
        s_dirty[s_ndirty++] = c;
    }
}

/**
 * @brief A new fruit, at an empty cell picked at random (none if the snake fills the grid).
 */
static void place_fruit(void)
{
    s_fruit = -1;
    if (s_len >= SNAKE_CELLS) {
        return;
    }
    int k = (int)(rnd() % (uint32_t)(SNAKE_CELLS - s_len));
    for (int c = 0; c < SNAKE_CELLS; c++) {
        if (!M->occ[c] && k-- == 0) {
            s_fruit = c;
            break;
        }
    }
    s_fruit_kind = rnd();
    dirty(s_fruit);
}

/**
 * @brief The direction from one cell to its neighbour.
 * @param[in] a  a cell
 * @param[in] b  a neighbour of it
 * @return 0 east, 1 south, 2 west, 3 north
 */
static int dir_to(int a, int b)
{
    const int d = b - a;
    return d == 1 ? 0 : d == SNAKE_N ? 1 : d == -1 ? 2 : 3;
}

/* (documented in saver_snake_core.h) */
void snake_free(void)
{
    free(M);
    M = NULL;
    s_len = 0;
    s_fruit = -1;
}

/* (documented in saver_snake_core.h) */
bool snake_start(uint32_t seed)
{
    if (!M && !(M = malloc(sizeof(*M)))) {
        return false;
    }
    make_cycle();
    s_rng = seed ? seed : 0x9E3779B9u;
    memset(M->occ, 0, sizeof(M->occ));
    memset(M->links, 0, sizeof(M->links));
    s_len = 0;
    s_steps = 0;
    s_ndirty = 0;
    for (int i = 0; i < SNAKE_START; i++) {      /* along the cycle from its start: the tail first */
        const int c = M->cyc[i];
        s_head_i = i;
        M->body[i] = (uint16_t)c;
        M->occ[c] = 1;
        M->id[c] = s_steps++;
        if (i) {
            const int p = M->cyc[i - 1];
            M->links[p] |= (uint8_t)(1u << dir_to(p, c));
            M->links[c] |= (uint8_t)(1u << dir_to(c, p));
        }
        s_len++;
    }
    s_dir = 0;
    place_fruit();
    return true;
}

/**
 * @brief The cell k from the head.
 * @param[in] k  0 the head .. s_len - 1 the tail
 * @return the cell
 */
static int body(int k)
{
    return M->body[(s_head_i - k + SNAKE_CELLS) % SNAKE_CELLS];
}

/**
 * @brief Where the head goes next: the next cell on the cycle, or a shortcut to a neighbour further along it
 *        (toward the fruit, not past it, leaving SNAKE_SPARE free cells before the tail).
 * @return the cell
 */
static int next_cell(void)
{
    const int head = body(0), tail = body(s_len - 1);
    int best = M->cyc[(M->ord[head] + 1) % SNAKE_CELLS], best_far = 1;
    if (s_fruit < 0) {
        return best;
    }
    const int to_tail = ahead(head, tail), to_fruit = ahead(head, s_fruit);
    const int hx = head % SNAKE_N, hy = head / SNAKE_N;
    for (int d = 0; d < 4; d++) {
        const int x = hx + DX[d], y = hy + DY[d];
        if (x < 0 || y < 0 || x >= SNAKE_N || y >= SNAKE_N) {
            continue;
        }
        const int c = y * SNAKE_N + x, far = ahead(head, c);
        if (M->occ[c] || far <= best_far || far > to_fruit || far >= to_tail - SNAKE_SPARE) {
            continue;
        }
        best = c;
        best_far = far;
    }
    return best;
}

/* (documented in saver_snake_core.h) */
int snake_step(void)
{
    s_ndirty = 0;
    if (!M || s_len >= SNAKE_CELLS) {
        return 0;
    }
    const int head = body(0), next = next_cell();
    const bool eat = next == s_fruit;
    if (!eat) {                                 /* the tail moves off first */
        const int tail = body(s_len - 1), before = body(s_len - 2);
        M->occ[tail] = 0;
        M->links[tail] = 0;
        M->links[before] &= (uint8_t)~(1u << dir_to(before, tail));
        s_len--;
        dirty(tail);
        dirty(before);
    }
    if (M->occ[next]) {                          /* (can't happen: the cycle keeps it free) */
        return 0;
    }
    s_dir = dir_to(head, next);
    s_head_i = (s_head_i + 1) % SNAKE_CELLS;
    M->body[s_head_i] = (uint16_t)next;
    M->occ[next] = 1;
    M->id[next] = s_steps++;
    M->links[head] |= (uint8_t)(1u << s_dir);
    M->links[next] = (uint8_t)(1u << ((s_dir + 2) & 3));
    s_len++;
    dirty(next);
    dirty(head);
    int ev = SNAKE_MOVED;
    if (eat) {
        ev |= SNAKE_ATE;
        place_fruit();
    }
    if (s_len >= SNAKE_CELLS) {
        ev |= SNAKE_FULL;
    }
    return ev;
}

/* (documented in saver_snake_core.h) */
int snake_len(void)
{
    return s_len;
}

/* (documented in saver_snake_core.h) */
void snake_cell(int i, int *x, int *y)
{
    if (!M || !s_len) {
        *x = *y = -1;
        return;
    }
    const int c = body(i < 0 ? 0 : i >= s_len ? s_len - 1 : i);
    *x = c % SNAKE_N;
    *y = c / SNAKE_N;
}

/* (documented in saver_snake_core.h) */
int snake_dir(void)
{
    return s_dir;
}

/* (documented in saver_snake_core.h) */
int snake_at(int x, int y, uint32_t *id, int *links)
{
    if (!M || x < 0 || y < 0 || x >= SNAKE_N || y >= SNAKE_N) {
        return 0;
    }
    const int c = y * SNAKE_N + x;
    if (!M->occ[c]) {
        return 0;
    }
    if (id) {
        *id = M->id[c];
    }
    if (links) {
        *links = M->links[c];
    }
    return c == body(0) ? 2 : 1;
}

/* (documented in saver_snake_core.h) */
uint32_t snake_fruit(int *x, int *y)
{
    *x = s_fruit < 0 ? -1 : s_fruit % SNAKE_N;
    *y = s_fruit < 0 ? -1 : s_fruit / SNAKE_N;
    return s_fruit_kind;
}

/* (documented in saver_snake_core.h) */
int snake_dirty(int *xs, int *ys)
{
    for (int i = 0; i < s_ndirty; i++) {
        xs[i] = s_dirty[i] % SNAKE_N;
        ys[i] = s_dirty[i] / SNAKE_N;
    }
    return s_ndirty;
}
