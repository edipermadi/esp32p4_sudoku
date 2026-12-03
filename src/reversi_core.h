/**
 * @file reversi_core.h
 * @ingroup reversi_core
 * @brief Reversi without LVGL: the board, the rules and the board's own player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup reversi_core Reversi core
 * @ingroup topic_games
 * @brief Eight by eight, two discs of each colour in the middle, black moving first. A disc goes where it
 *        traps a line (across, up or slanted) of the other colour's discs between itself and one of its own;
 *        those discs flip. A player with no such move passes; when neither has one the game is over, and
 *        the most discs wins. The board's player (reversi_best_move()) searches ahead (negamax, alpha-beta),
 *        scoring the positions it stops at by where the discs are (corners good, the squares next to them
 *        bad) and how many moves each side has; near the end it reads to the last disc. Easy looks one move
 *        ahead and picks among the near-best, Medium three, Hard as far as its node budget goes (about 1 s
 *        on the board). Plain C: no LVGL, nothing kept (the tests run it on the computer).
 *
 * Squares are numbered `row * 8 + col` from the top left; the board is two bitboards, one bit a square.
 * @{
 */

#define REVERSI_N 8                      /**< the board's side */
#define REVERSI_SQUARES 64               /**< its squares */
#define REVERSI_HIST 64                  /**< the most moves a game has (60 discs, and passes don't count) */

/** @brief The board's player's strength. */
typedef enum {
    REVERSI_EASY = 0,                    /**< one move ahead, any near the best */
    REVERSI_MEDIUM,                      /**< three moves ahead */
    REVERSI_HARD,                        /**< as deep as the node budget goes; the last moves read exactly */
} reversi_level_t;

/** @brief A position: the discs and who moves. */
typedef struct {
    uint64_t disc[2];                    /**< each colour's discs: 0 black, 1 white */
    uint8_t turn;                        /**< who moves: 0 black, 1 white */
    uint8_t passed;                      /**< the last move made the other colour pass (turn moved again) */
} reversi_pos_t;

/** @brief A game: the position and those before it (Undo). */
typedef struct {
    reversi_pos_t pos;                   /**< now */
    reversi_pos_t hist[REVERSI_HIST];    /**< the position before each move */
    uint8_t moves;                       /**< moves made */
    int8_t last;                         /**< the last move's square, -1: none */
} reversi_t;

/**
 * @brief The starting position: white on d4 and e5, black on e4 and d5, black to move.
 * @param[out] g  the game
 */
void reversi_init(reversi_t *g);
/**
 * @brief Whose turn it is.
 * @param[in] g  the game
 * @return 0 black, 1 white
 */
int reversi_turn(const reversi_t *g);
/**
 * @brief The squares the player to move can play.
 * @param[in] g  the game
 * @return one bit a square (0: none, the game over)
 */
uint64_t reversi_moves(const reversi_t *g);
/**
 * @brief Plays a disc for the player to move; the other colour passes if it then has no move.
 * @param[in,out] g  the game
 * @param[in] sq  0..63
 * @return the discs flipped (0: not a legal move, nothing done)
 */
uint64_t reversi_play(reversi_t *g, int sq);
/**
 * @brief Takes the last move back.
 * @param[in,out] g  the game
 * @return false: no move to take back
 */
bool reversi_undo(reversi_t *g);
/**
 * @brief What's on a square.
 * @param[in] g  the game
 * @param[in] sq  0..63
 * @return -1 empty, 0 black, 1 white
 */
int reversi_cell(const reversi_t *g, int sq);
/**
 * @brief A colour's discs on the board.
 * @param[in] g  the game
 * @param[in] who  0 black, 1 white
 * @return 0..64
 */
int reversi_count(const reversi_t *g, int who);
/**
 * @brief How the game stands.
 * @param[in] g  the game
 * @return -1 still going, 0 black won, 1 white won, 2 a draw
 */
int reversi_result(const reversi_t *g);
/**
 * @brief The board's move for the player to move.
 * @param[in] g  the game (still going)
 * @param[in] level  how hard it tries
 * @param[in] seed  for the choice between equal moves
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return a legal square, or -1 (the game is over)
 */
int reversi_best_move(const reversi_t *g, reversi_level_t level, uint32_t seed, uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
