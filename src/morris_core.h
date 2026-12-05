/**
 * @file morris_core.h
 * @ingroup morris_core
 * @brief Nine Men's Morris without LVGL: the rules, Undo, and the board's player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup morris_core Nine Men's Morris core
 * @ingroup topic_games
 * @brief 24 points on three squares, one inside another, joined at their sides' middles. Each side (white,
 *        which usually begins, and black) has nine pieces. First the pieces are placed one at a time on empty
 *        points; once all are down they move along a line to a neighbouring empty point; a side down to three
 *        pieces flies: any piece to any empty point. Three of a side's pieces in a line (a mill) just made, by
 *        placing or moving, takes one of the other side's pieces, but not one in a mill unless all of them are.
 *        A side with fewer than three pieces left (on the board and in hand), or with no move, loses; 50 moves
 *        each, once all are placed, without a mill is a draw. The board's player searches with alpha-beta
 *        (Easy two moves ahead, sometimes a worse move; Medium up to four, on a small budget of positions;
 *        Hard as deep as a larger budget allows). Plain C (the tests run it).
 * @{
 */

#define MORRIS_POINTS    24             /**< points on the board */
#define MORRIS_PIECES    9              /**< pieces a side */
#define MORRIS_MAX_MOVES 320            /**< more moves than a position can have (each take counted) */
#define MORRIS_QUIET     100            /**< moves (both sides) after the placing without a mill: a draw */
#define MORRIS_HIST      400            /**< the moves Undo can take back */

/** @brief The board's strength. */
typedef enum {
    MORRIS_EASY = 0,                    /**< two moves ahead, now and then a worse move */
    MORRIS_MEDIUM,                      /**< up to four moves ahead, on a small budget */
    MORRIS_HARD,                        /**< as deep as a budget of positions allows */
} morris_level_t;

/** @brief A position. */
typedef struct {
    uint32_t men[2];                    /**< each side's pieces on the board: bit = point (0 white, 1 black) */
    uint8_t hand[2];                    /**< each side's pieces still to place */
    uint8_t turn;                       /**< the side to move */
    uint8_t quiet;                      /**< moves since the last mill, once all are placed */
} morris_pos_t;

/** @brief A move: a piece placed or moved, and the piece it takes if it makes a mill. */
typedef struct {
    int8_t from;                        /**< the point it leaves (-1: placed from the hand) */
    int8_t to;                          /**< where it goes */
    int8_t take;                        /**< the other side's piece taken (-1: none) */
} morris_move_t;

/** @brief A game: the position, and the ones before it for Undo. */
typedef struct {
    morris_pos_t pos;                   /**< now */
    morris_pos_t hist[MORRIS_HIST];     /**< the positions before each move */
    morris_move_t last;                 /**< the last move made (to -1: none) */
    int moves;                          /**< moves made */
} morris_t;

/**
 * @brief A point's place on a 7 x 7 grid (the board's corners at 0 and 6; y 0 the top).
 * @param[in] pt  0..MORRIS_POINTS-1
 * @param[out] x  its column
 * @param[out] y  its row
 */
void morris_xy(int pt, int *x, int *y);
/**
 * @brief The point at a grid place.
 * @param[in] x  column, 0..6
 * @param[in] y  row, 0..6
 * @return the point (-1: none there)
 */
int morris_point(int x, int y);
/**
 * @brief Two points are joined by a line (a piece can step between them).
 * @param[in] a  a point
 * @param[in] b  another
 * @return true if so
 */
bool is_morris_adjacent(int a, int b);
/**
 * @brief The empty board, nine pieces in each hand, white to move.
 * @param[out] p  the position
 */
void morris_start(morris_pos_t *p);
/**
 * @brief A new game.
 * @param[out] g  the game
 * @param[in] first  who places first: 0 white, 1 black
 */
void morris_init(morris_t *g, int first);
/**
 * @brief What is on a point.
 * @param[in] p  the position
 * @param[in] pt  the point
 * @return 0 empty, 1 white, 2 black
 */
int morris_at(const morris_pos_t *p, int pt);
/**
 * @brief A point's piece is in a mill (three of its side in a line).
 * @param[in] men  that side's pieces
 * @param[in] pt  the point
 * @return true if so
 */
bool is_morris_in_mill(uint32_t men, int pt);
/**
 * @brief How a side moves now.
 * @param[in] p  the position
 * @param[in] side  0 white, 1 black
 * @return 0 placing, 1 moving along the lines, 2 flying (three pieces left)
 */
int morris_phase(const morris_pos_t *p, int side);
/**
 * @brief The side to move's moves (one for each piece a mill can take).
 * @param[in] p  the position
 * @param[out] out  gets them (MORRIS_MAX_MOVES)
 * @return how many
 */
int morris_moves(const morris_pos_t *p, morris_move_t *out);
/**
 * @brief Plays a move (one of morris_moves()'s).
 * @param[in,out] p  the position
 * @param[in] m  the move
 */
void morris_apply(morris_pos_t *p, const morris_move_t *m);
/**
 * @brief How the game stands.
 * @param[in] p  the position
 * @return -1 going on, 0 white won, 1 black won, 2 a draw
 */
int morris_result(const morris_pos_t *p);
/**
 * @brief Plays a move in a game, kept for Undo.
 * @param[in,out] g  the game
 * @param[in] m  the move
 */
void morris_play(morris_t *g, const morris_move_t *m);
/**
 * @brief Takes back the last move.
 * @param[in,out] g  the game
 * @return false if there's none to take back
 */
bool morris_undo(morris_t *g);
/**
 * @brief The board's move.
 * @param[in] p  the position (the board to move)
 * @param[in] level  how strong
 * @param[in] seed  a random seed (among equal moves, and Easy's slips)
 * @param[out] best  the move
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return false if there's no move
 */
bool morris_best_move(const morris_pos_t *p, morris_level_t level, uint32_t seed, morris_move_t *best,
                      uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
