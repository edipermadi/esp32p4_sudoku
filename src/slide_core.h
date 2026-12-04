/**
 * @file slide_core.h
 * @ingroup slide_core
 * @brief Sliding tiles without LVGL: a shuffle that can always be solved, sliding tiles, the solved check.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup slide_core Sliding tiles core
 * @ingroup topic_games
 * @brief Numbered tiles in a square frame, one space empty. Tapping a tile in the space's row or column
 *        slides it, and every tile between it and the space, one step toward the space. Putting the tiles
 *        in order, 1 at the top left and the space at the bottom right, solves it. 3 x 3, 4 x 4 or 5 x 5.
 *        The shuffle is a random order of the tiles, fixed when only half of all orders can be solved
 *        (two tiles swapped), and never the solved one. Plain C: no LVGL, nothing kept (the tests run it
 *        on the computer).
 *
 * Cells are numbered `row * n + col` from the top left; tiles 1..n*n-1, 0 the space.
 * @{
 */

#define SLIDE_MAX 5                      /**< the largest frame's side */
#define SLIDE_CELLS (SLIDE_MAX * SLIDE_MAX)   /**< its cells */

/** @brief The frame's size. */
typedef enum {
    SLIDE_3 = 0,                         /**< 3 x 3: 8 tiles */
    SLIDE_4,                             /**< 4 x 4: 15 tiles */
    SLIDE_5,                             /**< 5 x 5: 24 tiles */
} slide_level_t;

/** @brief A puzzle. */
typedef struct {
    uint8_t n;                           /**< the side */
    uint8_t level;                       /**< a slide_level_t */
    uint8_t space;                       /**< the empty cell */
    uint16_t moves;                      /**< tiles slid (a tap sliding three counts three) */
    uint8_t tile[SLIDE_CELLS];           /**< each cell's tile, 0: the space */
} slide_t;

/**
 * @brief The side of a level's frame.
 * @param[in] level  the size
 * @return 3, 4 or 5
 */
int slide_side(slide_level_t level);
/**
 * @brief A new shuffle: one that can be solved, not solved already.
 * @param[out] g  the puzzle
 * @param[in] level  its size
 * @param[in] seed  for the shuffle (0: a fixed one)
 */
void slide_init(slide_t *g, slide_level_t level, uint32_t seed);
/**
 * @brief A tile tapped: it and the tiles between it and the space slide one step toward the space.
 * @param[in,out] g  the puzzle
 * @param[in] cell  0..n*n-1
 * @return tiles slid (0: not in the space's row or column, the space itself, or solved already)
 */
int slide_tap(slide_t *g, int cell);
/**
 * @brief The tiles are in order.
 * @param[in] g  the puzzle
 * @return true if so
 */
bool is_slide_solved(const slide_t *g);
/**
 * @brief Tiles already in their place.
 * @param[in] g  the puzzle
 * @return how many, 0..n*n-1
 */
int slide_in_place(const slide_t *g);
/**
 * @brief An order of the tiles can be slid into the solved one (the parity of its swaps, with the space's
 *        row on an even side).
 * @param[in] tile  each cell's tile, 0 the space
 * @param[in] n  the side
 * @return true if so
 */
bool is_slide_solvable(const uint8_t *tile, int n);

/** @} */

#ifdef __cplusplus
}
#endif
