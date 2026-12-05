/**
 * @file saver_galton_core.h
 * @ingroup saver_galton_core
 * @brief A Galton board (bean machine), for the screen saver, without LVGL (drawn by ui_saver_galton.c).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_galton_core Galton board core
 * @ingroup ui_sudoku
 * @brief Balls dropped one at a time onto GT_ROWS rows of pegs, each row offset half a gap from the last, and
 *        caught in GT_BINS bins below. Each ball falls under gravity; the first peg it strikes in a row sends it
 *        left or right, a coin toss (on a real board, tiny differences in where it strikes decide), with a
 *        little bounce and a hop that lands it about on top of a peg of the next row. The bin it ends in counts
 *        its rights, a binomial draw, and the bins fill into a bell curve (the central limit theorem). The curve
 *        they should fill (the normal curve with the binomial's spread) is galton_expected().
 *
 * (Bounced off round pegs by plain physics, losing some speed at each hit, balls either fell into a zigzag down
 * the middle or skipped pegs sideways: the spread came out anywhere from none to three times the binomial's,
 * and changed a lot with small changes to the bounce. Hence the coin toss.)
 *
 * A ball that passes the last row of pegs drops into its bin, between dividers that rise to the last row's
 * pegs, and is steered to the next free place of the bin's stack (rows of 3 and 2, packed) as it falls. A run
 * drops GT_BALLS (fewer if a bin nearly fills: GT_BIN_SLOTS); once all have settled, they're held GT_HOLD steps, the bins' floor opens and they fall out,
 * and a new run starts. A step is 1 / GT_RATE s, of GT_SUB physics steps; the balls don't touch each other.
 * Positions are in screen pixels (720 x 720).
 * @{
 */

#define GT_ROWS         12                    /**< rows of pegs */
#define GT_BINS         (GT_ROWS + 1)         /**< bins */
#define GT_CX           360                   /**< the board's middle, px */
#define GT_GAP          48                    /**< pegs apart in a row, px (a bin's width) */
#define GT_ROW_H        28                    /**< rows apart, px */
#define GT_PEG_Y0       90                    /**< the first row's y, px */
#define GT_PEG_R        7                     /**< a peg's radius, px */
#define GT_BALL_R       6                     /**< a ball's radius, px */
#define GT_HALF         (GT_BINS * GT_GAP / 2)                 /**< the walls from the middle, px */
#define GT_BIN_TOP      (GT_PEG_Y0 + (GT_ROWS - 1) * GT_ROW_H) /**< the dividers' tops (the last row), px */
#define GT_FLOOR        712                   /**< the bins' floor, px */
#define GT_DROP_Y       50                    /**< where a ball is dropped from, px */
#define GT_BALLS        260                   /**< balls a run */
#define GT_RATE         30                    /**< steps a second, as the saver runs them */
#define GT_SUB          8                     /**< physics steps a step */
#define GT_RELEASE      6                     /**< steps between balls dropped (5 a second: a run's drop takes 52 s) */
#define GT_HOLD         (8 * GT_RATE)         /**< steps the full bins are held before they empty */
#define GT_BIN_SLOTS    70                    /**< a bin's places (14 rows of 3 and 2); no more balls are dropped once a
                                                   bin has 5 fewer (some may be on their way) */
#define GT_COLOURS      7                     /**< the balls' colours (ui_saver_galton.c's) */

/** @brief Where a ball is. */
typedef enum {
    GT_FREE,                                  /**< falling through the pegs */
    GT_IN_BIN,                                /**< falling in its bin, to its place */
    GT_SETTLED,                               /**< in its place, still */
    GT_FALLING,                               /**< falling out, the floor open */
    GT_GONE,                                  /**< gone below the screen */
} gt_where_t;

/** @brief A ball. */
typedef struct {
    float x, y;                               /**< its middle, px */
    float vx, vy;                             /**< its speed, px a second */
    uint8_t where;                            /**< gt_where_t */
    uint8_t colour;                           /**< 0..GT_COLOURS-1 */
    int8_t bin;                               /**< its bin, 0..GT_BINS-1 (-1: not in one yet) */
    int8_t row;                               /**< the last row of pegs it bounced off (-1: none yet) */
    uint8_t slot;                             /**< its place in the bin's stack */
} gt_ball_t;

/** @brief What a step did (galton_step()'s bits). */
enum {
    GT_EV_SETTLED = 1,                        /**< a ball settled in its place */
    GT_EV_OPEN = 2,                           /**< the floor opened: no ball is settled any more */
    GT_EV_RESTART = 4,                        /**< a new run started: no balls */
};

/**
 * @brief Starts a run: the random numbers seeded, the balls' memory (malloc()) taken if it isn't yet, no balls.
 * @param[in] seed  the random seed (any value; the same seed gives the same runs)
 * @return false if there was no memory
 */
bool galton_start(uint32_t seed);
/** @brief Gives the balls' memory back (galton_start() takes it again). */
void galton_free(void);
/**
 * @brief A step (1 / GT_RATE s): a ball dropped if it's time, every ball moved GT_SUB physics steps; the full
 *        bins held, then emptied, then a new run.
 * @return GT_EV_* bits
 */
int galton_step(void);
/**
 * @brief The balls dropped this run.
 * @param[out] n  gets how many
 * @return them (GT_GONE ones too)
 */
const gt_ball_t *galton_balls(int *n);
/**
 * @brief The balls a bin has caught this run.
 * @param[in] bin  0..GT_BINS-1
 * @return how many
 */
int galton_bin_count(int bin);
/**
 * @brief The place of a ball in a bin's stack: rows of 3 and of 2 between, packed, from the floor up.
 * @param[in] bin  0..GT_BINS-1
 * @param[in] slot  the place, 0 the first
 * @param[out] x  gets its middle, px
 * @param[out] y  gets it, px
 */
void galton_slot(int bin, int slot, float *x, float *y);
/**
 * @brief The height of stack the bell curve says the bins fill to at a run's end, at a point across the board:
 *        GT_BALLS times the normal curve with the binomial's spread (sqrt(GT_ROWS) / 2 bins), as rows of 3
 *        and 2.
 * @param[in] x  px
 * @return the height above the floor, px
 */
float galton_expected(float x);
/**
 * @brief Pegs' places, for the drawing.
 * @param[in] row  0..GT_ROWS-1
 * @param[in] k  -GT_BINS..GT_BINS
 * @param[out] x  gets the peg's x, px
 * @param[out] y  gets its y, px
 * @return false if there's no such peg (outside the walls)
 */
bool galton_peg(int row, int k, int *x, int *y);

/** @} */

#ifdef __cplusplus
}
#endif
