/**
 * @file mancala_core.h
 * @ingroup mancala_core
 * @brief Mancala (Kalah rules) without LVGL: the board, sowing, captures, the end and the board's own player.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup mancala_core Mancala core
 * @ingroup topic_games
 * @brief Two rows of six pits, four seeds in each, and a store for each player at the end of its row. A turn
 *        takes every seed from one of your pits and sows them one by one into the pits after it,
 *        counter-clockwise: along your row, into your store, along the other row (the other store skipped),
 *        and round again. The last seed in your store: you go again. The last seed in an empty pit of yours,
 *        with seeds in the pit opposite: both go into your store (a capture). When one row is empty after a
 *        move, the game ends and each player puts the seeds left in their own row into their store; the
 *        most seeds wins (Kalah, 6 pits, 4 seeds).
 *
 * The rules (mancala_rule_t): Kalah with 4 or 6 seeds a pit; Kalah with the empty capture (the last seed in an
 * empty pit of yours takes it even with the pit opposite empty); and Oware (Abapa): the same board, but the stores
 * only hold captures, nobody sows into them, and nobody plays again. A pit of 12 or more skips the pit it came from.
 * The last seed in the other row making a pit 2 or 3 takes it, and the pits before it in that row while they hold
 * 2 or 3 too (unless that would take every seed there: then nothing is taken). With the other row empty you must
 * sow into it if you can; if you can't, the game ends and you take your row. More than 24 captured wins; 100 moves
 * without a capture end the game, each taking the seeds on their side.
 *
 * The board's player (mancala_best_move()) searches the moves ahead (negamax with alpha-beta pruning; a move
 * that gives another turn is searched as the same player's), scoring by the stores and the seeds on each side:
 * Easy looks one move ahead and picks any move a third of the time, Medium six moves ahead, Hard deeper and
 * deeper within a node budget (about half a second on the board, under one; a smaller one in Oware). Plain C: no
 * LVGL, nothing kept (the tests run it on the computer).
 *
 * Pits are numbered counter-clockwise: 0..5 player 0's row (from its left), 6 its store, 7..12 player 1's row
 * (from its left, so 12 faces 0), 13 its store. Pit p faces pit 12 - p.
 * @{
 */

#define MANCALA_PITS  6                  /**< pits in a row */
#define MANCALA_MAX_SEEDS 6              /**< seeds in a pit at the start, at most (Kalah 6) */
#define MANCALA_MAX_ALL (2 * MANCALA_PITS * MANCALA_MAX_SEEDS)   /**< seeds in all, at most (72) */
#define MANCALA_CELLS (2 * MANCALA_PITS + 2)   /**< pits and stores (14) */
#define MANCALA_HIST  128                /**< the moves Undo can take back (older ones drop off) */

/** @brief The rules. */
typedef enum {
    MANCALA_KALAH4 = 0,                  /**< Kalah, 4 seeds a pit */
    MANCALA_KALAH6,                      /**< Kalah, 6 seeds a pit */
    MANCALA_KALAH_EMPTY,                 /**< Kalah, 4 seeds, the last seed in an empty pit of yours always captures */
    MANCALA_OWARE,                       /**< Oware (Abapa), 4 seeds */
    MANCALA_RULES                        /**< how many */
} mancala_rule_t;

/** @brief The board's player's strength. */
typedef enum {
    MANCALA_EASY = 0,                    /**< one move ahead, any move a third of the time */
    MANCALA_MEDIUM,                      /**< six moves ahead */
    MANCALA_HARD,                        /**< as deep as the node budget goes */
} mancala_level_t;

/** @brief A position. */
typedef struct {
    uint8_t pit[MANCALA_CELLS];          /**< seeds in each pit and store */
    uint8_t turn;                        /**< who moves: 0 or 1 */
    uint8_t rule;                        /**< mancala_rule_t */
    uint8_t quiet;                       /**< moves since the last capture (Oware: 100 end the game) */
} mancala_pos_t;

/** @brief What a move did, step by step (for showing it). */
typedef struct {
    uint8_t from;                        /**< the pit emptied */
    uint8_t n;                           /**< seeds sown */
    uint8_t path[MANCALA_MAX_ALL];       /**< where each went, in order */
    uint16_t took;                       /**< the pits a capture emptied (bit p: pit p), 0: none */
    uint8_t captured;                    /**< seeds the capture put in the store */
    bool again;                          /**< the last seed in the mover's store: it moves again */
    bool ended;                          /**< the game ended (the rows swept into the stores) */
} mancala_sow_t;

/** @brief A game. */
typedef struct {
    mancala_pos_t pos;                   /**< now */
    mancala_pos_t hist[MANCALA_HIST];    /**< the positions before the last moves (for Undo) */
    uint8_t undo;                        /**< how many of them there are */
    uint16_t moves;                      /**< moves made */
    uint8_t first;                       /**< who began: 0 or 1 */
    int8_t last;                         /**< the last move's pit, -1: none */
} mancala_t;

/**
 * @brief A new game: the rule's seeds in every pit, the stores empty.
 * @param[out] g  the game
 * @param[in] first  who begins: 0 or 1
 * @param[in] rule  the rules
 */
void mancala_init(mancala_t *g, int first, mancala_rule_t rule);
/**
 * @brief The seeds in the game (both rows and stores): 48, or 72 for Kalah 6.
 * @param[in] g  the game
 * @return how many
 */
int mancala_seeds(const mancala_t *g);
/**
 * @brief Whose turn it is.
 * @param[in] g  the game
 * @return 0 or 1
 */
int mancala_turn(const mancala_t *g);
/**
 * @brief The player to move can sow this pit: one of their row's, not empty, the game going on (Oware: and
 *        feeding the other row if it's empty).
 * @param[in] g  the game
 * @param[in] pit  0..MANCALA_CELLS-1
 * @return true if so
 */
bool is_mancala_playable(const mancala_t *g, int pit);
/**
 * @brief Sows a pit for the player to move.
 * @param[in,out] g  the game
 * @param[in] pit  the pit
 * @param[out] sow  gets what the move did (NULL: not wanted)
 * @return false if it can't be played (is_mancala_playable())
 */
bool mancala_play(mancala_t *g, int pit, mancala_sow_t *sow);
/**
 * @brief Takes the last move back.
 * @param[in,out] g  the game
 * @return false if there's none to take back
 */
bool mancala_undo(mancala_t *g);
/**
 * @brief How the game stands.
 * @param[in] g  the game
 * @return -1 still going, 0 or 1 who won, 2 a draw
 */
int mancala_result(const mancala_t *g);
/**
 * @brief The board's move for the player to move.
 * @param[in] g  the game (still going)
 * @param[in] level  how hard it tries
 * @param[in] seed  for the choice between equal moves (and Easy's slips)
 * @param[out] nodes  positions looked at (NULL: not wanted)
 * @return a playable pit, or -1 (the game is over)
 */
int mancala_best_move(const mancala_t *g, mancala_level_t level, uint32_t seed, uint32_t *nodes);

/** @} */

#ifdef __cplusplus
}
#endif
