/**
 * @file nono_core.h
 * @ingroup nono_core
 * @brief Nonogram without LVGL: the picture made, its clues, a line-by-line solver, marking cells.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup nono_core Nonogram core
 * @ingroup topic_games
 * @brief A square grid hiding a picture. Each row's and column's clue lists its runs of filled cells, in
 *        order (5 x 5 to 15 x 15). Filling the cells so every line matches its clue solves it. The picture
 *        is random blobs, mirrored half the time, and is only kept when a solver that looks at one line at a
 *        time (every way the line's runs still fit) fills it all: no guessing, and only one answer. A
 *        picture the solver gets stuck on has a cell it couldn't settle flipped and is tried again; one under
 *        a quarter or over three quarters filled, or with more than one line in five empty, is drawn again.
 *        Plain C: no LVGL, nothing kept (the tests run it on the computer).
 *
 * Cells are numbered `row * n + col` from the top left.
 * @{
 */

#define NONO_MAX   15                    /**< the largest grid's side */
#define NONO_CELLS (NONO_MAX * NONO_MAX) /**< its cells */
#define NONO_CLUES 8                     /**< the most runs in a line (15 cells) */

/** @brief The grid's size. */
typedef enum {
    NONO_5 = 0,                          /**< 5 x 5 */
    NONO_8,                              /**< 8 x 8 */
    NONO_10,                             /**< 10 x 10 */
    NONO_12,                             /**< 12 x 12 */
    NONO_15,                             /**< 15 x 15 */
} nono_level_t;

/** @brief What a cell is marked. */
typedef enum {
    NONO_BLANK = 0,                      /**< nothing */
    NONO_FILL,                           /**< filled */
    NONO_CROSS,                          /**< crossed: the player's note that it's empty */
} nono_mark_t;

/** @brief A puzzle and the player's marks. */
typedef struct {
    uint8_t n;                           /**< the side */
    uint8_t level;                       /**< a nono_level_t */
    uint16_t tries;                      /**< pictures (and flips) made before one solved (for checking) */
    uint8_t sol[NONO_CELLS];             /**< the picture: 1 filled */
    uint8_t mark[NONO_CELLS];            /**< the player's: a nono_mark_t */
    uint8_t row_cnt[NONO_MAX];           /**< each row's runs (0: an empty row) */
    uint8_t row_clue[NONO_MAX][NONO_CLUES];   /**< their lengths, left to right */
    uint8_t col_cnt[NONO_MAX];           /**< each column's runs */
    uint8_t col_clue[NONO_MAX][NONO_CLUES];   /**< their lengths, top to bottom */
} nono_t;

/**
 * @brief The side of a level's grid.
 * @param[in] level  the size
 * @return 5, 8, 10, 12 or 15
 */
int nono_side(nono_level_t level);
/**
 * @brief A new puzzle: a picture the line solver fills on its own, its clues, nothing marked.
 * @param[out] g  the puzzle
 * @param[in] level  its size
 * @param[in] seed  for the picture (0: a fixed one)
 */
void nono_init(nono_t *g, nono_level_t level, uint32_t seed);
/**
 * @brief The clues worked out from g->sol (nono_init() does it; for the tests).
 * @param[in,out] g  the puzzle: sol in, the clues out
 */
void nono_clues(nono_t *g);
/**
 * @brief Solves from the clues alone, a line at a time, as far as that goes.
 * @param[in] g  the puzzle (its clues)
 * @param[out] out  each cell: 1 filled, 0 empty, 2 not settled (NONO_CELLS of them)
 * @return the cells not settled (0: solved, and the answer is the only one), -1: the clues contradict
 */
int nono_line_solve(const nono_t *g, uint8_t *out);
/**
 * @brief Marks a cell.
 * @param[in,out] g  the puzzle
 * @param[in] cell  0..n*n-1
 * @param[in] mark  a nono_mark_t
 * @return true: it changed
 */
bool nono_set(nono_t *g, int cell, nono_mark_t mark);
/**
 * @brief A line's filled cells make exactly its clue (crosses and blanks both count as empty).
 * @param[in] g  the puzzle
 * @param[in] is_col  a column (else a row)
 * @param[in] i  which, 0..n-1
 * @return true if so
 */
bool is_nono_line_done(const nono_t *g, bool is_col, int i);
/**
 * @brief Every line matches its clue: solved (the answer is unique, so it's the picture).
 * @param[in] g  the puzzle
 * @return true if so
 */
bool is_nono_solved(const nono_t *g);
/**
 * @brief Cells filled.
 * @param[in] g  the puzzle
 * @return how many the player has filled
 */
int nono_filled(const nono_t *g);

/** @} */

#ifdef __cplusplus
}
#endif
