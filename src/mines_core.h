/**
 * @file mines_core.h
 * @ingroup mines_core
 * @brief Mines without LVGL: the grid, opening and flagging, and deals that logic alone can clear.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup mines_core Mines core
 * @ingroup topic_games
 * @brief A grid with mines hidden in it. Opening a cell shows how many of its eight neighbours hide a mine
 *        (a 0 opens its neighbours too); opening a mine loses; opening every other cell wins. Flags mark
 *        the mines you've found, and opening an open number whose flags are all placed opens the rest of
 *        its neighbours (chording). The mines are dealt at the first opening, away from it, so it always
 *        opens an area; and a deal is only kept when a solver working as a player would (each number's
 *        own count, one number's cells inside another's, the mines left in all) clears it from there
 *        without a guess. Easy 10 x 8 with 12 mines, Medium 13 x 10 with 24, Hard 16 x 12 with 40. Plain C:
 *        no LVGL, nothing kept (the tests run it on the computer).
 *
 * Cells are numbered `row * cols + col` from the top left.
 * @{
 */

#define MINES_MAX 192                    /**< the most cells (Hard: 16 x 12) */

/** @brief A grid's size and mines. */
typedef enum {
    MINES_EASY = 0,                      /**< 10 x 8, 12 mines */
    MINES_MEDIUM,                        /**< 13 x 10, 24 mines */
    MINES_HARD,                          /**< 16 x 12, 40 mines */
} mines_level_t;

/** @brief Where a game is. */
typedef enum {
    MINES_READY = 0,                     /**< nothing opened yet: the mines aren't dealt */
    MINES_PLAYING,                       /**< going on */
    MINES_WON,                           /**< every safe cell open */
    MINES_LOST,                          /**< a mine opened */
} mines_state_t;

/** @brief What a cell shows. */
typedef enum {
    MINES_HIDDEN = -1,                   /**< not opened */
    /* 0..8: open, that many mines next to it */
    MINES_FLAG = 9,                      /**< flagged */
    MINES_MINE = 10,                     /**< a mine shown at the end (lost: unflagged; won: all of them) */
    MINES_BOOM = 11,                     /**< the mine that was opened */
    MINES_WRONG = 12,                    /**< a flag on a cell without a mine, shown when lost */
} mines_view_t;

/** @brief A game. */
typedef struct {
    uint8_t cols;                        /**< columns */
    uint8_t rows;                        /**< rows */
    uint16_t mines;                      /**< mines in the grid */
    uint16_t opened;                     /**< cells open */
    uint16_t flags;                      /**< flags placed */
    int16_t boom;                        /**< the mine opened (lost), -1: none */
    uint8_t state;                       /**< a mines_state_t */
    uint8_t level;                       /**< a mines_level_t */
    uint32_t seed;                       /**< the deal's random state */
    uint32_t tries;                      /**< deals made before one could be cleared by logic (for checking) */
    uint8_t mine[MINES_MAX];             /**< 1: a mine */
    uint8_t open[MINES_MAX];             /**< 1: opened */
    uint8_t flag[MINES_MAX];             /**< 1: flagged */
    uint8_t num[MINES_MAX];              /**< mines next to each cell */
} mines_t;

/**
 * @brief An empty grid of a level, nothing dealt yet.
 * @param[out] g  the game
 * @param[in] level  its size
 * @param[in] seed  for the deal (0: a fixed one)
 */
void mines_init(mines_t *g, mines_level_t level, uint32_t seed);
/**
 * @brief Opens a cell (the first opening deals the mines). An open number with as many flags around it
 *        opens its other neighbours; a 0 opens its neighbours on and on.
 * @param[in,out] g  the game
 * @param[in] cell  0..cols*rows-1
 * @return how many cells opened (0: nothing to open; the game's state says if a mine was hit)
 */
int mines_open(mines_t *g, int cell);
/**
 * @brief Puts a flag on a hidden cell, or takes it off.
 * @param[in,out] g  the game
 * @param[in] cell  0..cols*rows-1
 * @return false: not a hidden cell, or the game isn't going on
 */
bool mines_flag(mines_t *g, int cell);
/**
 * @brief What a cell shows.
 * @param[in] g  the game
 * @param[in] cell  0..cols*rows-1
 * @return a mines_view_t, or 0..8 for an open cell's number
 */
int mines_view(const mines_t *g, int cell);
/**
 * @brief Mines not yet flagged (can go below 0 with too many flags).
 * @param[in] g  the game
 * @return mines less flags
 */
int mines_left(const mines_t *g);
/**
 * @brief A hidden cell that the open numbers prove safe (flags aren't trusted: only what's open counts).
 * @param[in] g  the game (going on)
 * @return the cell, or -1: none provable (or the game isn't going on)
 */
int mines_hint(const mines_t *g);

/** @} */

#ifdef __cplusplus
}
#endif
