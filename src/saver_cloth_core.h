/**
 * @file saver_cloth_core.h
 * @ingroup saver_cloth_core
 * @brief A sudoku grid as cloth blowing in the wind, for the screen saver, without LVGL (drawn by
 *        ui_saver_cloth.c).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_cloth_core Cloth core
 * @ingroup ui_sudoku
 * @brief A sudoku board as a sheet of cloth: CLOTH_N x CLOTH_N particles (CLOTH_SUB to a cell's side) joined by
 *        springs, hung from the top edge's four box corners and blown by a gusting wind. Each particle moves by
 *        Verlet steps (where it was and where it is give its speed); the springs are kept to their lengths by
 *        Jakobsen's relaxation (each pulled back in turn, CLOTH_ITERS times a step): along the threads
 *        (structural), across the diagonals (shear, so it doesn't fold like a net) and two apart (bend, so it
 *        has some body). Tethers keep every particle within its rest distance of each pin, so the hanging
 *        sheet doesn't stretch. The wind pushes on each bit of cloth by how squarely it faces the air going
 *        past (the wind less the cloth's own speed), which also damps the flapping.
 *
 *        A run starts flat and still, the wind rising over the first seconds. After CLOTH_RUN frames the pins let
 *        go one by one and the cloth blows away; when it has left the screen (or CLOTH_FALL frames later) the
 *        run is over and the next cloth (the next puzzle) is hung.
 *
 *        Units: px (y down, z away from the viewer); the view is a perspective from CLOTH_EYE px in front.
 * @{
 */

#define CLOTH_W         720                   /**< the view's size, px (the screen) */
#define CLOTH_SUB       3                     /**< particles to a cell's side (less one) */
#define CLOTH_N         (9 * CLOTH_SUB + 1)   /**< particles to the cloth's side */
#define CLOTH_CELL      60                    /**< a cell's side at rest, px */
#define CLOTH_TOP       70                    /**< where the cloth hangs from, px from the top */
#define CLOTH_ITERS     6                     /**< relaxation passes a step */
#define CLOTH_SUBSTEPS  2                     /**< steps a frame */
#define CLOTH_FPS       25                    /**< frames a second */
#define CLOTH_RUN       2250                  /**< frames hanging before the pins let go (90 s) */
#define CLOTH_FALL      300                   /**< frames at most from letting go to the next cloth (12 s) */
#define CLOTH_EYE       1300.0f               /**< the viewer's distance from the cloth at rest, px */

/**
 * @brief A new cloth, flat and still on its pins, the wind calm (its memory, about 40 KB from malloc(): PSRAM
 *        on the board, taken if it isn't yet).
 * @param[in] seed  the random seed for the wind (any value; the same seed, the same wind)
 * @return false if there was no memory for it
 */
bool cloth_start(uint32_t seed);
/** @brief Gives the cloth's memory back (cloth_start() takes it again). */
void cloth_free(void);
/**
 * @brief A frame: CLOTH_SUBSTEPS steps, then the view (cloth_node()) worked out.
 * @return true when the run is over (the cloth has blown away): time for cloth_start()
 */
bool cloth_step(void);
/**
 * @brief A particle as it shows.
 * @param[in] i  its column, 0..CLOTH_N-1
 * @param[in] j  its row, 0..CLOTH_N-1
 * @param[out] x  gets where, px
 * @param[out] y  gets where, px
 * @param[out] light  gets how lit the cloth is there, 0..1, minus if its back faces the viewer (-1..-0: back)
 */
void cloth_node(int i, int j, float *x, float *y, float *light);
/**
 * @brief A point of the cloth as it shows (between the particles, bilinear), for the digits.
 * @param[in] u  across, in cells, 0..9
 * @param[in] v  down, in cells, 0..9
 * @param[out] x  gets where, px
 * @param[out] y  gets where, px
 */
void cloth_map(float u, float v, float *x, float *y);
/**
 * @brief How far the threads are stretched past their lengths (for the tests; squeezed ones just wrinkle).
 * @return the worst stretch, as a fraction of a thread's length (0: none stretched)
 */
float cloth_strain(void);
/**
 * @brief Where a particle is (for the tests).
 * @param[in] i  its column, 0..CLOTH_N-1
 * @param[in] j  its row, 0..CLOTH_N-1
 * @param[out] p  gets x, y, z, px
 */
void cloth_pos(int i, int j, float p[3]);
/**
 * @brief How many of the four pins still hold (for the tests).
 * @return 0..4
 */
int cloth_pins(void);

/** @} */

#ifdef __cplusplus
}
#endif
