/**
 * @file pairs_core.h
 * @ingroup pairs_core
 * @brief Pairs without LVGL: the deal, turning cards over, matches, turns and scores.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup pairs_core Pairs core
 * @ingroup topic_games
 * @brief Cards face down in a grid, each face on exactly two of them. Turn two over: a match stays face up
 *        (and, with two players, scores and plays again); two that differ turn back at the next card
 *        turned (or when the screen says so), the turn passing to the other player. All matched ends the
 *        game: alone, the moves (pairs of cards turned) are the score; with two players, the most pairs
 *        wins. 4 x 4 (8 pairs), 5 x 4 (10), 6 x 5 (15), 8 x 6 (24), 10 x 6 (30) or 10 x 7 (35). The
 *        faces are numbers 0..pool-1 picked at random (the screen draws them: emoji of one group). Plain C:
 *        no LVGL, nothing kept (the tests run it on the computer).
 *
 * Cards are numbered `row * cols + col` from the top left.
 * @{
 */

#define PAIRS_MAX 70                     /**< the most cards (10 x 7) */

/** @brief The grid's size. */
typedef enum {
    PAIRS_SMALL = 0,                     /**< 4 x 4, 8 pairs */
    PAIRS_MEDIUM,                        /**< 5 x 4, 10 pairs */
    PAIRS_LARGE,                         /**< 6 x 5, 15 pairs */
    PAIRS_HUGE,                          /**< 8 x 6, 24 pairs */
    PAIRS_GIANT,                         /**< 10 x 6, 30 pairs */
    PAIRS_FULL,                          /**< 10 x 7, 35 pairs (the whole screen) */
} pairs_level_t;

/** @brief What turning a card did. */
typedef enum {
    PAIRS_NONE = 0,                      /**< nothing: face up already, or the game is over */
    PAIRS_FIRST,                         /**< the first card of a move is up */
    PAIRS_MATCH,                         /**< the second matches the first: both stay up */
    PAIRS_MISS,                          /**< the second doesn't: both turn back at the next card (pairs_hide()) */
} pairs_flip_t;

/** @brief A game. */
typedef struct {
    uint8_t cols;                        /**< columns */
    uint8_t rows;                        /**< rows */
    uint8_t level;                       /**< a pairs_level_t */
    uint8_t players;                     /**< 1 or 2 */
    uint8_t turn;                        /**< whose turn, 0 or 1 (two players) */
    uint8_t found;                       /**< pairs matched */
    uint16_t moves;                      /**< pairs of cards turned */
    uint8_t score[2];                    /**< pairs each player has found */
    int8_t up[2];                        /**< the cards up this move (-1: none) */
    uint8_t face[PAIRS_MAX];             /**< each card's face, 0..pool-1 */
    int8_t owner[PAIRS_MAX];             /**< who matched it: -1 not matched, else the player */
} pairs_t;

/**
 * @brief A new deal: the faces picked from 0..pool-1 and shuffled.
 * @param[out] g  the game
 * @param[in] level  its size
 * @param[in] players  1 or 2
 * @param[in] pool  faces to pick from (at least the pairs needed)
 * @param[in] seed  for the deal (0: a fixed one)
 */
void pairs_init(pairs_t *g, pairs_level_t level, int players, int pool, uint32_t seed);
/**
 * @brief Turns a card face up. Two cards that differ, still up from the move before, turn back first.
 * @param[in,out] g  the game
 * @param[in] card  0..cols*rows-1
 * @return what it did
 */
pairs_flip_t pairs_flip(pairs_t *g, int card);
/**
 * @brief Turns back two cards that differ (the move ends; with two players the turn passes).
 * @param[in,out] g  the game
 * @return false: none were up
 */
bool pairs_hide(pairs_t *g);
/**
 * @brief A card is face up (matched, or up this move).
 * @param[in] g  the game
 * @param[in] card  0..cols*rows-1
 * @return true if so
 */
bool is_pairs_up(const pairs_t *g, int card);
/**
 * @brief Every pair is matched.
 * @param[in] g  the game
 * @return true if so
 */
bool is_pairs_done(const pairs_t *g);
/**
 * @brief The cards in play.
 * @param[in] g  the game
 * @return cols * rows
 */
int pairs_cards(const pairs_t *g);
/**
 * @brief Two players' result.
 * @param[in] g  the game (done)
 * @return 0 or 1: who won, 2: a draw
 */
int pairs_winner(const pairs_t *g);

/** @} */

#ifdef __cplusplus
}
#endif
