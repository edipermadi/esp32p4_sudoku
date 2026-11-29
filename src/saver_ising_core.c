/**
 * @file saver_ising_core.c
 * @ingroup saver_ising_core
 * @brief The Ising model of a magnet: Metropolis sweeps on a wrapping lattice, the temperature on a cycle.
 */
#include "saver_ising_core.h"
#include <math.h>
#include <stdlib.h>

/** @brief A point of the temperature's cycle: from it on, the temperature goes in a line to the next one's. */
typedef struct {
    uint16_t s;                           /**< when, seconds into the cycle */
    float t;                              /**< the temperature then */
} ising_key_t;

/** @brief The cycle (from noise): cold (the domains grow), to critical and held, hot, back to critical, cold. Cold
 *         is 1.8, not colder: there the domains still fizz at their edges, and one doesn't win too soon. */
static const ising_key_t KEYS[] = {
    {0, 1.8f}, {25, 1.8f},                /* quenched: domains grow and merge */
    {45, (float)ISING_TC}, {95, (float)ISING_TC},    /* warmed to critical: the domains fray into fractals */
    {115, 3.5f}, {125, 3.5f},             /* melted: noise */
    {165, (float)ISING_TC}, {215, (float)ISING_TC},  /* cooled to critical: patches of every size come up */
    {235, 1.8f}, {255, 1.8f},             /* cold: they line up into domains again */
};
#define KEY_COUNT ((int)(sizeof(KEYS) / sizeof(KEYS[0])))   /**< the cycle's points */

static int8_t *is_spin;                   /**< the spins, ISING_N per row: +1 or -1 */
static uint16_t *is_chg;                  /**< the spins flipped since ising_changes_clear() (indexes, each once) */
static uint8_t *is_dirty;                 /**< each spin: listed in is_chg */
static int is_nchg;                       /**< how many */
static uint32_t is_rng = 1;               /**< the random numbers' state (xorshift32, never 0) */
static uint32_t is_sweep;                 /**< sweeps into the cycle */
static double is_t;                       /**< the temperature the last sweep had */

/**
 * @brief A random number.
 * @return 32 random bits
 */
static uint32_t rnd(void)
{
    uint32_t x = is_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return is_rng = x;
}

/** @brief The spins random: noise. */
static void randomise(void)
{
    for (int i = 0; i < ISING_SPINS; i++) {
        is_spin[i] = (rnd() >> 31) ? 1 : -1;
    }
    ising_changes_clear();
}

/* (documented in saver_ising_core.h) */
bool ising_start(uint32_t seed)
{
    if (!is_spin) {
        is_spin = malloc(ISING_SPINS);
        is_chg = malloc(ISING_SPINS * sizeof(*is_chg));
        is_dirty = calloc(ISING_SPINS, 1);
    }
    if (!is_spin || !is_chg || !is_dirty) {
        ising_free();
        return false;
    }
    is_rng = seed * 2654435761u + 0x9E3779B9u;
    if (!is_rng) {
        is_rng = 1;
    }
    for (int k = 0; k < 8; k++) {                   /* (mixed in: nearby seeds part at once) */
        rnd();
    }
    randomise();
    is_sweep = 0;
    is_t = ising_temp_at(0);
    return true;
}

/* (documented in saver_ising_core.h) */
void ising_free(void)
{
    free(is_spin);
    free(is_chg);
    free(is_dirty);
    is_spin = NULL;
    is_chg = NULL;
    is_dirty = NULL;
    is_nchg = 0;
}

/* (documented in saver_ising_core.h) */
double ising_temp_at(uint32_t sweep)
{
    const double s = (double)sweep / ISING_RATE;
    for (int k = 0; k + 1 < KEY_COUNT; k++) {
        if (s < KEYS[k + 1].s) {
            const double u = (s - KEYS[k].s) / (KEYS[k + 1].s - KEYS[k].s);
            return KEYS[k].t + (KEYS[k + 1].t - KEYS[k].t) * u;
        }
    }
    return KEYS[KEY_COUNT - 1].t;
}

/* (documented in saver_ising_core.h) */
void ising_sweep(double t)
{
    is_t = t;
    if (!is_spin) {
        return;
    }
    /* the chance of a rise of 4 or 8 (the only ones: 2 x the spin x its 4 neighbours' sum), as 32-bit thresholds */
    const double p4 = exp(-4.0 / t), p8 = exp(-8.0 / t);
    const uint32_t th4 = p4 >= 1.0 ? UINT32_MAX : (uint32_t)(p4 * 4294967296.0);
    const uint32_t th8 = p8 >= 1.0 ? UINT32_MAX : (uint32_t)(p8 * 4294967296.0);
    for (int half = 0; half < 2; half++) {          /* (the checkerboard's halves: a spin's neighbours on the other) */
        for (int y = 0; y < ISING_N; y++) {
            const int8_t *up = is_spin + (y ? y - 1 : ISING_N - 1) * ISING_N;
            const int8_t *dn = is_spin + (y < ISING_N - 1 ? y + 1 : 0) * ISING_N;
            int8_t *row = is_spin + y * ISING_N;
            for (int x = (y + half) & 1; x < ISING_N; x += 2) {
                const int l = x ? x - 1 : ISING_N - 1, r = x < ISING_N - 1 ? x + 1 : 0;
                const int rise = 2 * row[x] * (row[l] + row[r] + up[x] + dn[x]);   /* -8, -4, 0, 4 or 8 */
                if (rise <= 0 || rnd() < (rise == 4 ? th4 : th8)) {
                    row[x] = (int8_t)-row[x];
                    const int i = y * ISING_N + x;
                    if (!is_dirty[i]) {
                        is_dirty[i] = 1;
                        is_chg[is_nchg++] = (uint16_t)i;
                    }
                }
            }
        }
    }
}

/* (documented in saver_ising_core.h) */
bool ising_step(void)
{
    if (is_sweep >= ISING_CYCLE) {
        randomise();
        is_sweep = 0;
        is_t = ising_temp_at(0);
        return true;
    }
    ising_sweep(ising_temp_at(is_sweep));
    is_sweep++;
    return false;
}

/* (documented in saver_ising_core.h) */
const uint16_t *ising_changes(int *n)
{
    *n = is_nchg;
    return is_chg;
}

/* (documented in saver_ising_core.h) */
void ising_changes_clear(void)
{
    for (int k = 0; k < is_nchg; k++) {
        is_dirty[is_chg[k]] = 0;
    }
    is_nchg = 0;
}

/* (documented in saver_ising_core.h) */
int ising_spin(int x, int y)
{
    return is_spin ? is_spin[y * ISING_N + x] : 0;
}

/* (documented in saver_ising_core.h) */
void ising_set(int x, int y, int s)
{
    if (is_spin) {
        is_spin[y * ISING_N + x] = (int8_t)(s < 0 ? -1 : 1);
    }
}

/* (documented in saver_ising_core.h) */
double ising_temp(void)
{
    return is_t;
}

/* (documented in saver_ising_core.h) */
uint32_t ising_sweeps(void)
{
    return is_sweep;
}

/* (documented in saver_ising_core.h) */
double ising_magnetisation(void)
{
    if (!is_spin) {
        return 0;
    }
    long sum = 0;
    for (int i = 0; i < ISING_SPINS; i++) {
        sum += is_spin[i];
    }
    return (double)sum / ISING_SPINS;
}

/* (documented in saver_ising_core.h) */
double ising_energy(void)
{
    if (!is_spin) {
        return 0;
    }
    long sum = 0;
    for (int y = 0; y < ISING_N; y++) {             /* (each pair once: a spin and its right and lower neighbours) */
        for (int x = 0; x < ISING_N; x++) {
            const int s = is_spin[y * ISING_N + x];
            sum += s * (is_spin[y * ISING_N + (x + 1) % ISING_N] + is_spin[((y + 1) % ISING_N) * ISING_N + x]);
        }
    }
    return -(double)sum / ISING_SPINS;
}
