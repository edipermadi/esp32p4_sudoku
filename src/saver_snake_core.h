/**
 * @file saver_snake_core.h
 * @ingroup saver_snake_core
 * @brief The snake screen saver without LVGL: a snake that eats fruit on a grid until it fills it.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_snake_core Snake core
 * @ingroup ui_sudoku
 * @brief A snake on a SNAKE_N x SNAKE_N grid eats a fruit at a time, each at a random empty cell, and grows by
 *        one with each, until it fills the whole grid. It never traps itself: it follows a Hamiltonian cycle (a
 *        round that passes every cell once: along the top row, down the other rows in a zigzag leaving the first
 *        column free, and back up the first column), so its body always lies along the cycle in order, tail to
 *        head, with the cells ahead of the head free up to the tail. While it's short it takes shortcuts: a step
 *        to a neighbour further along the cycle, toward the fruit, never past it, and never so far that fewer
 *        than SNAKE_SPARE free cells would be left before the tail; the body stays in cycle order, so the rule
 *        holds. Near the end it simply goes round. Plain C: no LVGL (the tests run it on the computer).
 * @{
 */

#define SNAKE_N     16                  /**< cells a side (even: the cycle needs it) */
#define SNAKE_CELLS (SNAKE_N * SNAKE_N) /**< cells in all */
#define SNAKE_SPARE 3                   /**< a shortcut leaves at least this many free cells before the tail */
#define SNAKE_START 3                   /**< the snake's length at the start */

/** @brief What a step did (snake_step()). */
typedef enum {
    SNAKE_MOVED = 1,                    /**< the head moved on */
    SNAKE_ATE = 2,                      /**< ... onto the fruit: one longer, a new fruit placed (if there's room) */
    SNAKE_FULL = 4,                     /**< the snake fills the grid: no more steps */
} snake_event_t;

/**
 * @brief A new snake (SNAKE_START long, at the cycle's start) and a fruit (its tables, ~3 KB, allocated the first
 *        time).
 * @param[in] seed  the random seed (any value; the same seed makes the same game)
 * @return false if there was no memory for it
 */
bool snake_start(uint32_t seed);
/** @brief The tables go (snake_start() makes them again). */
void snake_free(void);
/**
 * @brief One step: the head moves to its next cell (eating the fruit there, if any).
 * @return snake_event_t bits (0: it's full already)
 */
int snake_step(void);
/**
 * @brief The snake's length.
 * @return cells
 */
int snake_len(void);
/**
 * @brief A cell of the snake.
 * @param[in] i  0 the head .. snake_len() - 1 the tail
 * @param[out] x  its column
 * @param[out] y  its row
 */
void snake_cell(int i, int *x, int *y);
/**
 * @brief The way the head went last.
 * @return 0 east, 1 south, 2 west, 3 north
 */
int snake_dir(void);
/**
 * @brief A cell of the grid as the snake has it.
 * @param[in] x  its column
 * @param[in] y  its row
 * @param[out] id  the step the head came into it (each segment's own number: its colour), if it's the snake's
 * @param[out] links  bit d set: the snake goes on from it in direction d (0 east, 1 south, 2 west, 3 north)
 * @return 0 empty, 1 the snake's body, 2 its head
 */
int snake_at(int x, int y, uint32_t *id, int *links);
/**
 * @brief Where the fruit is.
 * @param[out] x  its column (-1: none, the snake fills the grid)
 * @param[out] y  its row
 * @return which fruit it is (a number for the caller to pick its picture by)
 */
uint32_t snake_fruit(int *x, int *y);
/**
 * @brief The cells the last step changed (the new head, the old head, the old tail, the new tail; a new fruit's).
 * @param[out] xs  their columns
 * @param[out] ys  their rows
 * @return how many (at most 6)
 */
int snake_dirty(int *xs, int *ys);

/** @} */

#ifdef __cplusplus
}
#endif
