/**
 * @file five_core.h
 * @ingroup five_core
 * @brief Five in a row without LVGL: the board, the rules and the board's own player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup five_core Five in a row core
 * @ingroup topic_games
 * @brief A 15 x 15 grid of points; players take turns putting a stone on an empty point, and five or more of
 *        a colour in a line (across, up or slanted) wins (freestyle: a line of six counts too). A full board
 *        is a draw. Black is player 0, white player 1; either may start.
 *
 * The board's player (five_best_move()) scores a position by every five-point window on the board: a window
 * holding stones of one colour only is worth more the more it holds (one, two, three, four), for that colour;
 * the score is kept up to date as stones go down, from the 20 windows through the point. It searches the
 * moves ahead (negamax with alpha-beta pruning) among the points near the stones, the most promising first
 * and only the best few at each turn; a four (a window one stone short of five) is always answered, past the
 * depth too, so a search never stops in the middle of a forced block. A move that makes five is taken, and
 * one the other side would make five on is blocked. Easy looks at its own move only, among the best few, and
 * misses a block now and then; Medium looks three moves ahead; Hard first looks for a win by fours alone (each
 * move a four, the other side forced to block, to five) and else searches deeper and deeper within a node
 * budget (about a second on the board). Plain C: no LVGL, nothing kept (the tests run it on the computer).
 *
 * Points are numbered `row * 15 + col` from the top left.
 * @{
 */

#define FIVE_N     15                    /**< the side */
#define FIVE_CELLS (FIVE_N * FIVE_N)     /**< the points */

/** @brief The board's player's strength. */
typedef enum {
    FIVE_EASY = 0,                       /**< its own move only, a block missed now and then */
    FIVE_MEDIUM,                         /**< three moves ahead */
    FIVE_HARD,                           /**< a win by fours, else as deep as the node budget goes */
} five_level_t;

/** @brief A game. */
typedef struct {
    uint8_t cell[FIVE_CELLS];            /**< each point: 0 empty, 1 black, 2 white */
    uint8_t hist[FIVE_CELLS];            /**< the points played, in order (for Undo) */
    uint8_t moves;                       /**< stones on the board */
    uint8_t first;                       /**< who started: 0 black, 1 white */
} five_t;

/**
 * @brief An empty board.
 * @param[out] g  the game
 * @param[in] first  who starts: 0 black, 1 white
 */
void five_init(five_t *g, int first);
/**
 * @brief Whose turn it is.
 * @param[in] g  the game
 * @return 0 black, 1 white
 */
int five_turn(const five_t *g);
/**
 * @brief A stone can go on the point: it's empty and the game isn't over.
 * @param[in] g  the game
 * @param[in] cell  0..FIVE_CELLS-1
 * @return true if so
 */
bool is_five_playable(const five_t *g, int cell);
/**
 * @brief Puts the player to move's stone on a point.
 * @param[in,out] g  the game
 * @param[in] cell  0..FIVE_CELLS-1
 * @return false if it can't go there (is_five_playable())
 */
bool five_play(five_t *g, int cell);
/**
 * @brief Takes the last stone back.
 * @param[in,out] g  the game
 * @return the point it came from, or -1 (none)
 */
int five_undo(five_t *g);
/**
 * @brief What's on a point.
 * @param[in] g  the game
 * @param[in] cell  0..FIVE_CELLS-1
 * @return -1 empty, 0 black, 1 white
 */
int five_cell(const five_t *g, int cell);
/**
 * @brief How the game stands.
 * @param[in] g  the game
 * @return -1 still going, 0 black won, 1 white won, 2 a draw
 */
int five_result(const five_t *g);
/**
 * @brief A point is part of the winning line(s).
 * @param[in] g  the game
 * @param[in] cell  0..FIVE_CELLS-1
 * @return true if so
 */
bool is_five_win_cell(const five_t *g, int cell);
/**
 * @brief The board's move for the player to move.
 * @param[in] g  the game (still going)
 * @param[in] level  how hard it tries
 * @param[in] seed  for the choice between equal moves (and Easy's slips)
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return a playable point, or -1 (the game is over)
 */
int five_best_move(const five_t *g, five_level_t level, uint32_t seed, uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
