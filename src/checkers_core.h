/**
 * @file checkers_core.h
 * @ingroup checkers_core
 * @brief Checkers (English draughts) without LVGL: the rules, and the board's player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup checkers_core Checkers core
 * @ingroup topic_games
 * @brief English draughts on the 32 dark squares of an 8 x 8 board: twelve men each, red along the bottom (it
 *        moves first), white along the top. A man steps diagonally forward to an empty square; a king (a man
 *        that reaches the far row) steps either way. A capture jumps a diagonal neighbour of the other colour
 *        onto the empty square behind it, and goes on jumping while it can (men forward only, kings either way);
 *        capturing is compulsory (any capturing move may be chosen, not necessarily the longest), and a man
 *        crowned by a capture stops there. The side with no move left loses; 80 moves (both sides) without a
 *        capture or a man's step is a draw. The board's player: alpha-beta search, captures searched to the
 *        end, deeper the harder (Hard: iterative deepening on a node budget). Plain C (the tests run it).
 * @{
 */

#define CHECKERS_SQ       32            /**< the dark squares, 0 at the bottom left (red's side), 4 a row */
#define CHECKERS_MAX_MOVES 64           /**< more than any position has */
#define CHECKERS_MAX_PATH 12            /**< a move's squares landed on, at most */
#define CHECKERS_QUIET    80            /**< moves without a capture or a man's step: a draw */
#define CHECKERS_HIST     400           /**< the moves Undo can take back */

/** @brief The board's player's strength. */
typedef enum {
    CHECKERS_EASY = 0,                  /**< two moves ahead, now and then a worse move */
    CHECKERS_MEDIUM,                    /**< six moves ahead */
    CHECKERS_HARD,                      /**< as deep as the node budget goes */
} checkers_level_t;

/** @brief A position. */
typedef struct {
    uint32_t man[2];                    /**< each side's men (bit: square; 0 red, 1 white) */
    uint32_t king[2];                   /**< each side's kings */
    uint8_t turn;                       /**< 0 red, 1 white to move */
    uint8_t quiet;                      /**< moves since a capture or a man's step */
} checkers_pos_t;

/** @brief A move. */
typedef struct {
    uint8_t from;                       /**< the square it starts on */
    uint8_t n;                          /**< squares landed on (1: a step or one jump) */
    uint8_t path[CHECKERS_MAX_PATH];    /**< them, in order (the last: where it ends) */
    uint32_t caps;                      /**< the squares captured (0: a step) */
    bool crowned;                       /**< a man that ends on the far row */
} checkers_move_t;

/** @brief A game: the position and what Undo needs. */
typedef struct {
    checkers_pos_t pos;                 /**< now */
    checkers_pos_t hist[CHECKERS_HIST]; /**< the positions before each move */
    checkers_move_t last;               /**< the last move made (n 0: none) */
    int moves;                          /**< moves made */
} checkers_t;

/**
 * @brief The starting position, red to move.
 * @param[out] p  gets it
 */
void checkers_start(checkers_pos_t *p);
/**
 * @brief A new game.
 * @param[out] g  the game
 * @param[in] first  who moves first: 0 red, 1 white
 */
void checkers_init(checkers_t *g, int first);
/**
 * @brief A dark square's place on the board.
 * @param[in] sq  0..CHECKERS_SQ-1
 * @param[out] x  its column, 0 (left) .. 7
 * @param[out] y  its row, 0 (red's side, the bottom) .. 7
 */
void checkers_xy(int sq, int *x, int *y);
/**
 * @brief The dark square at a place.
 * @param[in] x  column 0..7
 * @param[in] y  row 0..7
 * @return the square, or -1 (a light square, or off the board)
 */
int checkers_sq(int x, int y);
/**
 * @brief What's on a square.
 * @param[in] p  the position
 * @param[in] sq  the square
 * @return 0 empty, 1 a red man, 2 a red king, 3 a white man, 4 a white king
 */
int checkers_at(const checkers_pos_t *p, int sq);
/**
 * @brief Every legal move (captures only, if there are any).
 * @param[in] p  the position
 * @param[out] out  gets them (CHECKERS_MAX_MOVES)
 * @return how many (0: the side to move has lost)
 */
int checkers_moves(const checkers_pos_t *p, checkers_move_t *out);
/**
 * @brief A move made on a position (no checks: one from checkers_moves()).
 * @param[in,out] p  the position
 * @param[in] m  the move
 */
void checkers_apply(checkers_pos_t *p, const checkers_move_t *m);
/**
 * @brief How the game stands.
 * @param[in] p  the position
 * @return -1 going on, 0 red won, 1 white won, 2 a draw
 */
int checkers_result(const checkers_pos_t *p);
/**
 * @brief Plays a move in a game.
 * @param[in,out] g  the game
 * @param[in] m  one of checkers_moves()
 */
void checkers_play(checkers_t *g, const checkers_move_t *m);
/**
 * @brief Takes the last move back.
 * @param[in,out] g  the game
 * @return false if there was none
 */
bool checkers_undo(checkers_t *g);
/**
 * @brief The board's move for the side to move.
 * @param[in] p  the position (still going)
 * @param[in] level  how hard it tries
 * @param[in] seed  for the choice between equal moves (and Easy's slips)
 * @param[out] best  gets the move
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return false if there is no move
 */
bool checkers_best_move(const checkers_pos_t *p, checkers_level_t level, uint32_t seed, checkers_move_t *best,
                        uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
