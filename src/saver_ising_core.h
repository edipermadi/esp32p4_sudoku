/**
 * @file saver_ising_core.h
 * @ingroup saver_ising_core
 * @brief The Ising model of a magnet, for the screen saver, without LVGL (drawn by ui_saver_ising.c).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup saver_ising_core Ising core
 * @ingroup ui_sudoku
 * @brief A magnet as ISING_N x ISING_N tiny magnets (spins), each pointing up (+1) or down (-1), on a lattice whose
 *        edges wrap around. Neighbours pointing the same way lower the energy (by 1 a pair, J = 1), and the
 *        temperature T shakes them: Metropolis steps, a spin at a time, flip one if that lowers the energy, else
 *        with the chance e^(-rise / T). Cold, the spins line up in domains that grow and merge; hot, they're
 *        noise; at the critical temperature (Onsager's 2 / ln(1 + sqrt 2), about 2.269) there are patches of
 *        every size, a fractal.
 *
 * A sweep steps every spin once, the lattice's two checkerboard halves in turn (a spin's neighbours are all on the
 * other half), and lists the spins it flipped (ising_changes(), each once until ising_changes_clear(), however many
 * sweeps), for the drawing. The temperature follows a cycle
 * (ising_temp_at()), ISING_CYCLE sweeps long, then it starts again from noise: quenched cold (the domains grow),
 * warmed to the critical temperature and held there, melted hot, cooled back to critical and held, then cold
 * again.
 * @{
 */

#define ISING_N         180                   /**< spins a side (each 4 x 4 px on the screen) */
#define ISING_SPINS     (ISING_N * ISING_N)   /**< spins */
#define ISING_RATE      25                    /**< sweeps a second, as the saver runs them (the cycle's clock) */
#define ISING_CYCLE     (255 * ISING_RATE)    /**< sweeps a cycle (255 s), then noise again */
#define ISING_TC        2.269185314           /**< the critical temperature, 2 / ln(1 + sqrt 2) */

/**
 * @brief Starts: the random numbers seeded, the lattice's memory (about 100 KB, from malloc(): PSRAM on the board)
 *        taken if it isn't yet, the spins random (noise), the cycle at its start.
 * @param[in] seed  the random seed (any value; the same seed gives the same runs)
 * @return false if there was no memory
 */
bool ising_start(uint32_t seed);
/** @brief Gives the lattice's memory back (ising_start() takes it again). */
void ising_free(void);
/**
 * @brief The temperature the cycle has at a sweep.
 * @param[in] sweep  sweeps into the cycle, 0..ISING_CYCLE-1 (later: the last one's)
 * @return it
 */
double ising_temp_at(uint32_t sweep);
/**
 * @brief The cycle's next sweep at its temperature (ising_sweep()); or, once the cycle has ended, the spins random
 *        again and the cycle from its start (no sweep).
 * @return true if it started again (every spin to draw again; ising_changes() cleared)
 */
bool ising_step(void);
/**
 * @brief One sweep at a temperature (ising_step()'s; for the tests): every spin stepped once, the flipped ones
 *        added to ising_changes()' list (those not on it yet).
 * @param[in] t  the temperature (> 0)
 */
void ising_sweep(double t);
/**
 * @brief The spins flipped since ising_changes_clear() (by any sweeps since; one flipped back is listed too).
 * @param[out] n  gets how many
 * @return their indexes, y * ISING_N + x, each once
 */
const uint16_t *ising_changes(int *n);
/** @brief The list of flipped spins emptied (once they're drawn). */
void ising_changes_clear(void);
/**
 * @brief A spin.
 * @param[in] x  column, 0..ISING_N-1
 * @param[in] y  row, 0..ISING_N-1
 * @return +1 (up) or -1 (down); 0 without the lattice
 */
int ising_spin(int x, int y);
/**
 * @brief Sets a spin (for the tests).
 * @param[in] x  column, 0..ISING_N-1
 * @param[in] y  row, 0..ISING_N-1
 * @param[in] s  +1 or -1
 */
void ising_set(int x, int y, int s);
/**
 * @brief The temperature now (the cycle's, as the last ising_step() had it).
 * @return it
 */
double ising_temp(void);
/**
 * @brief Sweeps into the cycle.
 * @return 0..ISING_CYCLE
 */
uint32_t ising_sweeps(void);
/**
 * @brief The magnetisation: the spins' mean, -1 (all down) .. +1 (all up).
 * @return it
 */
double ising_magnetisation(void);
/**
 * @brief The energy a spin: minus the neighbour pairs pointing alike, less those that don't, over the spins;
 *        -2 all lined up, about 0 noise.
 * @return it
 */
double ising_energy(void);

/** @} */

#ifdef __cplusplus
}
#endif
