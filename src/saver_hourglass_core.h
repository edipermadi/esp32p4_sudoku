/**
 * @file saver_hourglass_core.h
 * @ingroup saver_hourglass_core
 * @brief An hourglass of falling sand, for the screen saver, without LVGL (drawn by ui_saver_hourglass.c).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_hourglass_core Hourglass core
 * @ingroup ui_sudoku
 * @brief Sand as grains on a HG_N x HG_N grid of cells, in a glass of two bulbs joined by a neck 3 cells wide.
 *        Each step, row by row from the bottom up, a grain falls into the cell below if it's empty, else slides
 *        down to the left or right (a random side first; the cell beside it must be empty too), else stays: a
 *        falling sand automaton. A cell a grain left stays shut until the next step, so a gap climbs up through
 *        packed sand a row a step and the falling stream breaks into grains. The piles stand at 45 degrees (sand's
 *        angle of repose, roughly), the top bulb drains through a crater over the neck, and the bulbs' walls are
 *        never shallower than 45 degrees, so no grain is left on them.
 *
 * The glass is symmetric about the neck's row (HG_MID): turning it over (hourglass_flip()) mirrors the rows, and
 * the pile that lay in the bottom bulb hangs from the top one's end and falls. The grains keep their colours:
 * the sand starts in HG_BANDS layers, each grain a shade of its layer, and the layers show how sand drains (the
 * middle first, the sides avalanching in) and mix a little more at each turn. The steps' changed cells are
 * listed (hourglass_changes()), for the drawing.
 * @{
 */

#define HG_N            180                   /**< cells a side (each 4 x 4 px on the screen) */
#define HG_MID          90                    /**< the neck's row (the glass mirrors about it) */
#define HG_HALF         82                    /**< rows from the neck to each end of the glass */
#define HG_TOP          (HG_MID - HG_HALF)    /**< the top bulb's first row */
#define HG_BOTTOM       (HG_MID + HG_HALF)    /**< the bottom bulb's last row */
#define HG_RISE         78                    /**< rows over which the bulb widens from the neck (smoothstep) */
#define HG_NECK_W       1                     /**< the neck's half width, cells (3 wide) */
#define HG_BULB_W       50                    /**< the bulbs' half width, cells (101 wide) */
#define HG_FILL         62                    /**< the top bulb filled to this share of it, % */
#define HG_BANDS        6                     /**< the sand's layers (colours) */
#define HG_SHADES       4                     /**< the shades within a layer */
#define HG_RATE         57                    /**< steps a second, as the saver runs them (it drains in about 50 s, then
                                                   waits for the next minute) */
#define HG_EMPTY        0                     /**< a cell: no grain */
#define HG_GLASS        0xFF                  /**< a cell: outside the glass */

/**
 * @brief Starts: the random numbers seeded, the grid's memory (about 100 KB, from malloc(): PSRAM on the board)
 *        taken if it isn't yet, the glass empty, the top bulb filled from the neck up in layers.
 * @param[in] seed  the random seed (any value; the same seed gives the same runs)
 * @return false if there was no memory
 */
bool hourglass_start(uint32_t seed);
/** @brief Gives the grid's memory back (hourglass_start() takes it again). */
void hourglass_free(void);
/**
 * @brief The glass's half width at a row.
 * @param[in] y  the row, 0..HG_N-1
 * @return cells either side of the middle column (HG_N / 2), or -1 outside the glass's rows
 */
int hourglass_half_width(int y);
/**
 * @brief A step: every grain falls or slides once if it can, from the bottom row up; the cells it changes listed.
 * @return how many grains moved
 */
int hourglass_step(void);
/** @brief The glass turned over: its rows mirrored about the neck's (hourglass_changes() not filled: all of it
 *         is to be drawn again). */
void hourglass_flip(void);
/**
 * @brief A cell.
 * @param[in] x  column, 0..HG_N-1
 * @param[in] y  row, 0..HG_N-1
 * @return HG_EMPTY, HG_GLASS, or a grain: 1 + layer * HG_SHADES + shade (HG_GLASS without the grid)
 */
uint8_t hourglass_cell(int x, int y);
/**
 * @brief The grains.
 * @return how many (0 without the grid)
 */
int hourglass_grains(void);
/**
 * @brief The grains still in the top bulb (above the neck's row).
 * @return how many
 */
int hourglass_above(void);
/**
 * @brief The cells changed since hourglass_changes_clear() (by any steps since).
 * @param[out] n  gets how many
 * @return their indexes, y * HG_N + x, each once
 */
const uint16_t *hourglass_changes(int *n);
/** @brief The list of changed cells emptied (once they're drawn). */
void hourglass_changes_clear(void);

/** @} */

#ifdef __cplusplus
}
#endif
