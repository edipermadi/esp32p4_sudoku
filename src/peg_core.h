/**
 * @file peg_core.h
 * @ingroup peg_core
 * @brief Peg solitaire without LVGL: the board, the starting patterns, jumps, Undo, and the solver behind Hint.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup peg_core Peg solitaire core
 * @ingroup topic_games
 * @brief The cross-shaped board of 33 holes (a 7 x 7 square without its corners' 2 x 2). A peg jumps over a
 *        neighbouring peg, across or down, into the empty hole beyond, and the peg jumped over is taken off.
 *        The aim: one peg left, in the centre. Six starting patterns, from 6 pegs to the full board's 32, each
 *        checked to finish in the centre. The solver (a depth-first search that remembers the positions it
 *        found hopeless, the board's eight symmetries taken as one, and cutting lines whose pagoda weights can no
 *        longer reach the centre) finds a jump that still leads to the
 *        finish, or shows there is none. Plain C (the tests run it).
 * @{
 */

#define PEG_N       7                   /**< the board's side, holes */
#define PEG_CELLS   (PEG_N * PEG_N)     /**< places on the square (the corners' aren't holes) */
#define PEG_CENTRE  (3 * PEG_N + 3)     /**< the centre hole */
#define PEG_MAX_JUMPS 76                /**< every jump the board has (more than a position can have) */
#define PEG_HIST    32                  /**< jumps a game can have, and Undo take back */

/** @brief The starting patterns. */
typedef enum {
    PEG_CROSS = 0,                      /**< 6 pegs: a small cross */
    PEG_PLUS,                           /**< 9: a plus sign */
    PEG_FIREPLACE,                      /**< 11: the top arm and the middle round the centre */
    PEG_PYRAMID,                        /**< 16: a triangle on the middle row */
    PEG_ARROW,                          /**< 17: an arrow pointing up */
    PEG_FULL,                           /**< 32: every hole but the centre */
    PEG_BOARDS                          /**< how many */
} peg_board_t;

/** @brief A jump. */
typedef struct {
    uint8_t from;                       /**< the peg that jumps (y * PEG_N + x) */
    uint8_t over;                       /**< the peg taken */
    uint8_t to;                         /**< the empty hole it lands in */
} peg_jump_t;

/** @brief A game. */
typedef struct {
    uint64_t pegs;                      /**< the holes with a peg: bit y * PEG_N + x */
    peg_board_t board;                  /**< the pattern it began from */
    uint64_t hist[PEG_HIST];            /**< the pegs before each jump */
    peg_jump_t last;                    /**< the last jump (from == to: none) */
    int moves;                          /**< jumps made */
} peg_t;

/**
 * @brief A place on the square is a hole.
 * @param[in] x  column, 0..6
 * @param[in] y  row, 0..6
 * @return true if so
 */
bool is_peg_hole(int x, int y);
/**
 * @brief A pattern's name.
 * @param[in] b  the pattern
 * @return its name ("Cross" ...)
 */
const char *peg_board_name(peg_board_t b);
/**
 * @brief A pattern's pegs.
 * @param[in] b  the pattern
 * @return the pegs
 */
uint64_t peg_board_pegs(peg_board_t b);
/**
 * @brief A new game.
 * @param[out] g  the game
 * @param[in] b  the pattern
 */
void peg_init(peg_t *g, peg_board_t b);
/**
 * @brief Pegs left.
 * @param[in] pegs  the pegs
 * @return how many
 */
int peg_count(uint64_t pegs);
/**
 * @brief The jumps there are.
 * @param[in] pegs  the pegs
 * @param[out] out  gets them (PEG_MAX_JUMPS)
 * @return how many
 */
int peg_jumps(uint64_t pegs, peg_jump_t *out);
/**
 * @brief Plays a jump, if it's one there is.
 * @param[in,out] g  the game
 * @param[in] from  the peg
 * @param[in] to  where it lands
 * @return false if it isn't a jump
 */
bool peg_jump(peg_t *g, int from, int to);
/**
 * @brief Takes back the last jump.
 * @param[in,out] g  the game
 * @return false if there's none
 */
bool peg_undo(peg_t *g);
/**
 * @brief How the game stands.
 * @param[in] pegs  the pegs
 * @return -1 a jump left, 0 solved (one peg, in the centre), 1 one peg elsewhere, 2 stuck with more
 */
int peg_result(uint64_t pegs);
/**
 * @brief Looks for a way to finish with one peg in the centre.
 * @param[in] pegs  the pegs now
 * @param[in] budget  positions to look at, at most (0: no limit)
 * @param[out] first  the way's first jump (when there is one; NULL: not wanted)
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return 1 there's a way, 0 there's none, -1 the budget ran out (or no memory) before it could tell
 */
int peg_solve(uint64_t pegs, uint32_t budget, peg_jump_t *first, uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
