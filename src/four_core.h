/**
 * @file four_core.h
 * @ingroup four_core
 * @brief Four in a row without LVGL: the board, the rules and the board's own player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup four_core Four in a row core
 * @ingroup topic_games
 * @brief Seven columns of six: a disc dropped into a column lands on the lowest free cell; four of a colour
 *        in a line (across, up or slanted) wins, a full board is a draw. Red is player 0, yellow player 1;
 *        either may start. The board's player (four_best_move()) searches the moves ahead (negamax with
 *        alpha-beta pruning, centre columns first), scoring the positions it stops at by the lines still
 *        open to each side: Easy looks one move ahead and misses some threats, Medium four, Hard as far as
 *        its node budget lets it (about 1 s on the board). Plain C: no LVGL, nothing kept (the tests run it
 *        on the computer).
 *
 * The board is two bitboards: bit `col * 7 + row` (row 0 at the bottom; each column's seventh bit stays
 * empty, so lines don't wrap from one column into the next).
 * @{
 */

#define FOUR_COLS 7                     /**< columns */
#define FOUR_ROWS 6                     /**< rows */
#define FOUR_CELLS (FOUR_COLS * FOUR_ROWS)   /**< cells */

/** @brief The board's player's strength. */
typedef enum {
    FOUR_EASY = 0,                      /**< one move ahead, a block missed now and then */
    FOUR_MEDIUM,                        /**< four moves ahead */
    FOUR_HARD,                          /**< as deep as the node budget goes */
} four_level_t;

/** @brief A game. */
typedef struct {
    uint64_t disc[2];                   /**< each player's discs (bit col * 7 + row) */
    uint8_t height[FOUR_COLS];          /**< discs in each column */
    uint8_t hist[FOUR_CELLS];           /**< the columns played, in order (for Undo) */
    uint8_t moves;                      /**< discs on the board */
    uint8_t first;                      /**< who started: 0 red, 1 yellow */
} four_t;

/**
 * @brief An empty board.
 * @param[out] g  the game
 * @param[in] first  who starts: 0 red, 1 yellow
 */
void four_init(four_t *g, int first);
/**
 * @brief Whose turn it is.
 * @param[in] g  the game
 * @return 0 red, 1 yellow
 */
int four_turn(const four_t *g);
/**
 * @brief A disc can go into the column: it isn't full and the game isn't over.
 * @param[in] g  the game
 * @param[in] col  0..FOUR_COLS-1
 * @return true if so
 */
bool is_four_playable(const four_t *g, int col);
/**
 * @brief Drops the player to move's disc into a column.
 * @param[in,out] g  the game
 * @param[in] col  0..FOUR_COLS-1
 * @return the row it landed on (0: the bottom), or -1 (not playable)
 */
int four_play(four_t *g, int col);
/**
 * @brief Takes the last disc back.
 * @param[in,out] g  the game
 * @return the column it came from, or -1 (none)
 */
int four_undo(four_t *g);
/**
 * @brief What's in a cell.
 * @param[in] g  the game
 * @param[in] col  0..FOUR_COLS-1
 * @param[in] row  0..FOUR_ROWS-1 (0: the bottom)
 * @return -1 empty, 0 red, 1 yellow
 */
int four_cell(const four_t *g, int col, int row);
/**
 * @brief How the game stands.
 * @param[in] g  the game
 * @return -1 still going, 0 red won, 1 yellow won, 2 a draw
 */
int four_result(const four_t *g);
/**
 * @brief A cell is part of the winning line(s).
 * @param[in] g  the game
 * @param[in] col  0..FOUR_COLS-1
 * @param[in] row  0..FOUR_ROWS-1
 * @return true if so
 */
bool is_four_win_cell(const four_t *g, int col, int row);
/**
 * @brief The board's move for the player to move.
 * @param[in] g  the game (still going)
 * @param[in] level  how hard it tries
 * @param[in] seed  for the choice between equal moves (and Easy's slips)
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return a playable column, or -1 (the game is over)
 */
int four_best_move(const four_t *g, four_level_t level, uint32_t seed, uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
