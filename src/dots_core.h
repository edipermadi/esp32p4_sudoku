/**
 * @file dots_core.h
 * @ingroup dots_core
 * @brief Dots and Boxes without LVGL: the lines, boxes, turns and scores, Undo, and the board's player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup dots_core Dots and Boxes core
 * @ingroup topic_games
 * @brief A square of dots, 3 x 3 to 5 x 5 boxes. The players take turns drawing a line between two
 *        neighbouring dots; drawing a box's fourth side wins the box and draws again. Every line drawn ends
 *        the game: the most boxes wins. The board's player: Easy takes a box when it can, otherwise draws
 *        any line about half the time; Medium takes every box, draws a line that hands nothing over while
 *        there is one, and then hands over the fewest boxes; Hard plays as Medium until the position is
 *        small enough to search to the end (a table of positions met, a node budget), and from there plays
 *        perfectly, declining the last two boxes of a chain when that keeps control. Plain C: no LVGL,
 *        nothing kept (the tests run it on the computer).
 *
 * Lines are numbered: the horizontal ones first, `row * size + col` (rows 0..size from the top), then the
 * vertical ones, `H + row * (size + 1) + col` (H = (size + 1) * size). Boxes are `row * size + col`.
 * @{
 */

#define DOTS_MAX_SIZE 5                  /**< the largest board, in boxes a side */
#define DOTS_MAX_LINES 60                /**< its lines */
#define DOTS_MAX_BOXES 25                /**< its boxes */

/** @brief The board's strength. */
typedef enum {
    DOTS_EASY = 0,                       /**< takes a box when it can, else a line at random half the time */
    DOTS_MEDIUM,                         /**< takes boxes, safe lines, then the smallest handout */
    DOTS_HARD,                           /**< Medium, then a search to the end when it's small enough */
} dots_level_t;

/** @brief A game. */
typedef struct {
    uint8_t size;                        /**< boxes a side: 3, 4 or 5 */
    uint8_t first;                       /**< who drew first, 0 or 1 */
    uint8_t turn;                        /**< whose turn */
    uint8_t moves;                       /**< lines drawn */
    uint8_t score[2];                    /**< boxes each has */
    uint64_t drawn;                      /**< bit per line: drawn */
    uint8_t hist[DOTS_MAX_LINES];        /**< the lines in the order drawn */
    uint8_t who[DOTS_MAX_LINES];         /**< who drew each */
    int8_t owner[DOTS_MAX_BOXES];        /**< each box's owner, -1: open */
} dots_t;

/**
 * @brief A new game.
 * @param[out] g  the game
 * @param[in] size  boxes a side, 3..5
 * @param[in] first  who draws first, 0 or 1
 */
void dots_init(dots_t *g, int size, int first);
/**
 * @brief The lines on this board.
 * @param[in] g  the game
 * @return 2 * size * (size + 1)
 */
int dots_lines(const dots_t *g);
/**
 * @brief A line is drawn.
 * @param[in] g  the game
 * @param[in] line  0..dots_lines()-1
 * @return true if so
 */
bool is_dots_drawn(const dots_t *g, int line);
/**
 * @brief Draws a line for the player whose turn it is.
 * @param[in,out] g  the game
 * @param[in] line  0..dots_lines()-1
 * @return boxes it won (0: the turn passes; 1 or 2: the same player again), -1: drawn already or no such line
 */
int dots_play(dots_t *g, int line);
/**
 * @brief Takes back the last line (and any boxes it won).
 * @param[in,out] g  the game
 * @return false: nothing to take back
 */
bool dots_undo(dots_t *g);
/**
 * @brief Every line is drawn.
 * @param[in] g  the game
 * @return true if so
 */
bool is_dots_over(const dots_t *g);
/**
 * @brief The result.
 * @param[in] g  the game (over)
 * @return 0 or 1: who won, 2: a draw
 */
int dots_winner(const dots_t *g);
/**
 * @brief A box's sides drawn.
 * @param[in] g  the game
 * @param[in] box  0..size*size-1
 * @return 0..4
 */
int dots_sides(const dots_t *g, int box);
/**
 * @brief The board's line for the player to move.
 * @param[in] g  the game (not over)
 * @param[in] level  how well
 * @param[in] seed  for picking among equal lines
 * @param[out] nodes  positions searched (Hard's search; may be NULL)
 * @return the line
 */
int dots_best_move(const dots_t *g, dots_level_t level, uint32_t seed, uint32_t *nodes);
/**
 * @brief The best the player to move can do from here to the end, both playing perfectly (Hard's search;
 *        for the tests).
 * @param[in] g  the game
 * @param[in] budget  the most positions to search
 * @param[out] value  the boxes still open the player to move ends up with, less the other's
 * @return false: over the budget (value not set)
 */
bool dots_solve(const dots_t *g, uint32_t budget, int *value);

/** @} */

#ifdef __cplusplus
}
#endif
