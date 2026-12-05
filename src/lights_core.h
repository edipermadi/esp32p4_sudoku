/**
 * @file lights_core.h
 * @ingroup lights_core
 * @brief Lights Out without LVGL: a deal that can always be cleared, pressing a cell, the fewest presses that
 *        clear the grid (for the hint).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup lights_core Lights Out core
 * @ingroup topic_games
 * @brief A square grid of lights, some on. Pressing a cell switches it and its four neighbours (up, down,
 *        left, right; fewer at the edge): on goes off, off goes on. Every light off clears the grid. 3 x 3 to
 *        7 x 7.
 *
 * Pressing twice undoes a press, and the order doesn't matter, so a way to clear the grid is a set of cells
 * each pressed once: the solution of a linear system over GF(2) (a cell's light is the sum of the presses on
 * it and its neighbours). lights_solve() solves it by Gaussian elimination; on 4 x 4 and 5 x 5 the system has
 * more than one solution (some presses together change nothing) and it tries every one for the fewest
 * presses. A deal is the lights left by pressing a random set of cells, so it can always be cleared (on
 * 4 x 4 and 5 x 5 most patterns can't); it is dealt again while it is cleared already or too short.
 * Plain C: no LVGL, nothing kept (the tests run it on the computer).
 *
 * Cells are numbered `row * n + col` from the top left; a grid's lights are bits of a 64-bit word, bit `cell`.
 * @{
 */

#define LIGHTS_MAX   7                       /**< the largest grid's side */
#define LIGHTS_CELLS (LIGHTS_MAX * LIGHTS_MAX)   /**< its cells */

/** @brief The grid's size. */
typedef enum {
    LIGHTS_3 = 0,                            /**< 3 x 3 */
    LIGHTS_4,                                /**< 4 x 4 */
    LIGHTS_5,                                /**< 5 x 5: the classic one */
    LIGHTS_6,                                /**< 6 x 6 */
    LIGHTS_7,                                /**< 7 x 7 */
} lights_level_t;

/** @brief A game. */
typedef struct {
    uint8_t n;                               /**< the side */
    uint8_t level;                           /**< a lights_level_t */
    uint8_t best;                            /**< the fewest presses that clear the deal */
    uint16_t presses;                        /**< presses so far */
    uint64_t on;                             /**< the lights on: bit `cell` */
    uint64_t start;                          /**< the deal's lights (lights_restart()) */
} lights_t;

/**
 * @brief The side of a level's grid.
 * @param[in] level  the size
 * @return 3..7
 */
int lights_side(lights_level_t level);
/**
 * @brief The lights a press on a cell switches: it and its neighbours.
 * @param[in] cell  0..n*n-1
 * @param[in] n  the side, 1..LIGHTS_MAX
 * @return their bits
 */
uint64_t lights_mask(int cell, int n);
/**
 * @brief A new deal: one that can be cleared, at least n presses from cleared.
 * @param[out] g  the game
 * @param[in] level  its size
 * @param[in] seed  for the deal (0: a fixed one)
 */
void lights_init(lights_t *g, lights_level_t level, uint32_t seed);
/**
 * @brief The same deal again, no presses.
 * @param[in,out] g  the game
 */
void lights_restart(lights_t *g);
/**
 * @brief A cell pressed: it and its neighbours switched, the press counted.
 * @param[in,out] g  the game
 * @param[in] cell  0..n*n-1
 * @return false if it wasn't (outside the grid, or cleared already)
 */
bool lights_press(lights_t *g, int cell);
/**
 * @brief Every light is off.
 * @param[in] g  the game
 * @return true if so
 */
bool is_lights_solved(const lights_t *g);
/**
 * @brief The lights on.
 * @param[in] g  the game
 * @return how many, 0..n*n
 */
int lights_lit(const lights_t *g);
/**
 * @brief The fewest presses that turn every light off.
 * @param[in] on  the lights on
 * @param[in] n  the side, 1..LIGHTS_MAX
 * @param[out] presses  gets the cells to press, a bit each (0 if it can't be cleared)
 * @return false if no presses clear it
 */
bool lights_solve(uint64_t on, int n, uint64_t *presses);

/** @} */

#ifdef __cplusplus
}
#endif
