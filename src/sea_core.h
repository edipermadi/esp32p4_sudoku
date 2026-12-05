/**
 * @file sea_core.h
 * @ingroup sea_core
 * @brief Sea battle without LVGL: the fleets, the shots, and the board's gunner.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup sea_core Sea battle core
 * @ingroup topic_games
 * @brief Two fleets on 10 x 10 grids, yours and the board's, each of five ships (5, 4, 3, 3 and 2 cells long, in
 *        a line across or down) placed at random, never touching (not even corner to corner). Each side in turn
 *        fires at a cell of the other's grid: a miss, a hit, or a hit that sinks a ship (all its cells hit).
 *        A sunk ship is shown, and the cells round it, where no other ship can be, are marked as water. The first
 *        to sink the other's whole fleet wins. The board's gunner sees only what its shots told it: Easy fires
 *        at random (but often tries next to a hit), Medium hunts on a checkerboard and follows a hit along its
 *        line, Hard works out, from every way the ships still afloat could lie, the cell most likely to hold one.
 *        Plain C (the tests run it).
 * @{
 */

#define SEA_N     10                    /**< cells a side */
#define SEA_CELLS (SEA_N * SEA_N)       /**< cells in a grid */
#define SEA_SHIPS 5                     /**< ships in a fleet */

/** @brief The board's gunner's strength. */
typedef enum {
    SEA_EASY = 0,                       /**< at random, and next to a hit half the time */
    SEA_MEDIUM,                         /**< a checkerboard hunt, then along the hit ship */
    SEA_HARD,                           /**< where a ship is likeliest */
} sea_level_t;

/** @brief A cell as the side firing at it knows it. */
typedef enum {
    SEA_UNKNOWN = 0,                    /**< not fired at */
    SEA_MISS,                           /**< fired at: water */
    SEA_HIT,                            /**< fired at: a ship, still afloat */
    SEA_SUNK,                           /**< a ship sunk there */
    SEA_CLEAR,                          /**< water next to a sunk ship (no shot needed) */
} sea_seen_t;

/** @brief One side's grid: its fleet and the shots at it. */
typedef struct {
    uint8_t ship[SEA_CELLS];            /**< 0 water, 1..SEA_SHIPS the ship there */
    uint8_t seen[SEA_CELLS];            /**< what the other side knows of each cell (sea_seen_t) */
    uint8_t hits[SEA_SHIPS];            /**< each ship's cells hit */
} sea_grid_t;

/** @brief A game: grid 0 is yours, grid 1 the board's (or player 2's). */
typedef struct {
    sea_grid_t grid[2];                 /**< the two fleets */
    uint8_t turn;                       /**< who fires next: 0 you, 1 the other side */
    int shots[2];                       /**< shots each side has fired */
    int last[2];                        /**< each side's last shot's cell (-1: none yet) */
} sea_t;

/** @brief What a shot did. */
typedef enum {
    SEA_SHOT_BAD = 0,                   /**< not allowed (fired at before, the game over) */
    SEA_SHOT_MISS,                      /**< water */
    SEA_SHOT_HIT,                       /**< a ship hit */
    SEA_SHOT_SUNK,                      /**< ... and sunk */
} sea_shot_t;

/**
 * @brief A ship's length.
 * @param[in] k  0..SEA_SHIPS-1
 * @return cells
 */
int sea_ship_len(int k);
/**
 * @brief A fleet placed at random (nothing fired at yet).
 * @param[out] g  the grid
 * @param[in,out] seed  the random state
 */
void sea_deal(sea_grid_t *g, uint32_t *seed);
/**
 * @brief A new game: both fleets placed at random.
 * @param[out] s  the game
 * @param[in] first  who fires first: 0 you, 1 the other side
 * @param[in] seed  the random seed
 */
void sea_init(sea_t *s, int first, uint32_t seed);
/**
 * @brief Fires at the other side's grid, the side to move's shot; the turn passes.
 * @param[in,out] s  the game
 * @param[in] cell  0..SEA_CELLS-1 (row * SEA_N + column)
 * @return what it did
 */
sea_shot_t sea_fire(sea_t *s, int cell);
/**
 * @brief A ship is sunk.
 * @param[in] g  its grid
 * @param[in] k  the ship, 0..SEA_SHIPS-1
 * @return true if so
 */
bool is_sea_sunk(const sea_grid_t *g, int k);
/**
 * @brief How the game stands.
 * @param[in] s  the game
 * @return -1 going on, 0 you won, 1 the other side won
 */
int sea_result(const sea_t *s);
/**
 * @brief The board's shot at a grid, from what it knows of it (seen[], and the ships sunk).
 * @param[in] g  the grid fired at
 * @param[in] level  how well it aims
 * @param[in,out] seed  the random state
 * @return the cell (-1: none left)
 */
int sea_ai_shot(const sea_grid_t *g, sea_level_t level, uint32_t *seed);

/** @} */

#ifdef __cplusplus
}
#endif
