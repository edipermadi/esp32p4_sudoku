/**
 * @file ui_saver_maze3d.c
 * @ingroup ui_sudoku
 * @brief The 3D maze screen saver: a walk through a random maze at eye level (saver_maze3d_core.c), its walls in
 *        3Blue1Brown's blues, panelled (bevelled panels, rivets, a glowing strip), fading into the dark, the
 *        exit's wall in yellow panels, pulsing; at the exit the picture fades out and a new maze fades in.
 * A worker task on the worker core moves the walk on by the time gone by and casts the whole picture into a
 * second picture (saver_pic_back()) while LVGL shows the first; the timer swaps them (saver_pic_swap()) and hands
 * the one shown back to the worker, so casting and redrawing overlap.
 */
#include "ui_internal.h"
#include "saver_maze3d_core.h"
#include "esp_timer.h"
#include "esp_cache.h"
#include <math.h>

#define MZ_FRAME_MS     10                      /**< the timer looks for a finished picture each, ms */
#define MZ_WAIT_MS      100                     /**< the worker waits at most this for a swap, ms (then looks again) */
#define MZ_MAX_STEP_MS  200                     /**< the most a frame moves the walk on (after a stall) */
#define MZ_PULSE_MS     1600                    /**< the exit's glow: a pulse each */

static uint16_t *mz_back;                 /**< the second picture: the worker's to paint while !mz_ready */
static lv_timer_t *mz_timer;              /**< looks for a finished picture each MZ_FRAME_MS */
static TaskHandle_t mz_task;              /**< the worker (NULL: none) */
static volatile bool mz_ready;            /**< mz_back is painted, waiting to be swapped in */
static volatile bool mz_quit;             /**< the worker should stop */
static volatile bool mz_gone;             /**< the worker has stopped */
static uint32_t mz_pulse_ms;              /**< the glow's clock (the worker's) */
static maze3d_colours_t mz_col;           /**< the colours, faded (the worker's) */

/** @brief Each material's colour: how much of the wall's colour (else black), and toward white. */
static const struct {
    float base;                           /**< the wall's colour times this */
    float white;                          /**< then mixed this far toward white (the glow: toward its colour) */
    bool glow;                            /**< it glows: its own colour, fogged less */
} MAT[MAZE3D_MATS] = {
    [MAZE3D_SEAM] = {0.22f, 0.0f, false},       [MAZE3D_BEVEL_DARK] = {0.50f, 0.0f, false},
    [MAZE3D_FACE] = {0.82f, 0.0f, false},       [MAZE3D_FACE_LOW] = {0.74f, 0.0f, false},
    [MAZE3D_BEVEL_LIGHT] = {1.0f, 0.30f, false}, [MAZE3D_GLOW] = {1.0f, 1.0f, true},
    [MAZE3D_GLOW_EDGE] = {0.9f, 0.45f, true},   [MAZE3D_RIVET] = {0.95f, 0.20f, false},
};

/**
 * @brief A material's colour on a wall of one colour, at a brightness.
 * @param[in] wall  the wall's colour, 0xRRGGBB
 * @param[in] glow  the glowing strip's colour
 * @param[in] m  the material
 * @param[in] near  0..255: the fog and the fades (the glow uses lit instead)
 * @param[in] lit  0..255: the same for what glows
 * @return RGB565
 */
static uint16_t mat_colour(uint32_t wall, uint32_t glow, int m, int near, int lit)
{
    const uint32_t toward = MAT[m].glow ? glow : 0xFFFFFF;
    const int w = (int)(MAT[m].white * 255);
    const uint32_t r = ((wall >> 16 & 255) * (255 - w) + (toward >> 16 & 255) * w) / 255;
    const uint32_t g = ((wall >> 8 & 255) * (255 - w) + (toward >> 8 & 255) * w) / 255;
    const uint32_t b = ((wall & 255) * (255 - w) + (toward & 255) * w) / 255;
    return saver_pic_mix(0x000000, r << 16 | g << 8 | b, (int)((MAT[m].glow ? lit : near) * MAT[m].base));
}

/**
 * @brief The colours at a brightness: each wall's materials from near to far into the dark (what glows fogged
 *        less, pulsing), the exit's panels in yellow.
 * @param[in] bright  0..255 (the fades)
 */
static void make_colours(int bright)
{
    static const uint32_t WALL[2] = {SV_BLUE, SV_BLUE_D};
    const int pulse = 170 + (int)(85 * (1.0f + sinf(mz_pulse_ms * 6.2831853f / MZ_PULSE_MS)) / 2);
    for (int s = 0; s < MAZE3D_SHADES; s++) {
        const float u = 1.0f - (float)s / (MAZE3D_SHADES - 1);                    /* 1 near .. 0 far */
        const int near = (int)(bright * (0.06f + 0.84f * u * u));    /* (falling faster near: a fog) */
        const int lit = (int)(bright * (0.30f + 0.70f * u));         /* (the glow cuts through the fog) */
        for (int m = 0; m < MAZE3D_MATS; m++) {
            for (int f = 0; f < 2; f++) {
                mz_col.wall[f][s][m] = mat_colour(WALL[f], SV_BLUE_A, m, near, lit);
            }
            mz_col.exit[s][m] = mat_colour(SV_YELLOW_E, SV_YELLOW_A, m, lit * pulse / 255, lit * pulse / 255);
        }
    }
    mz_col.sky_top = saver_pic_mix(0x000000, 0x000000, bright);
    mz_col.sky_mid = saver_pic_mix(0x000000, 0x0A1C24, bright);
    mz_col.floor_mid = saver_pic_mix(0x000000, 0x0E1A1F, bright);
    mz_col.floor_bottom = saver_pic_mix(0x000000, 0x2B4652, bright);
    mz_col.print = saver_pic_mix(0x000000, SV_BLUE_A, bright);
    mz_col.light = saver_pic_mix(0x000000, 0xEAF7FB, bright);
    mz_col.fixture = saver_pic_mix(0x000000, 0x1E2E35, bright);
}

/**
 * @brief The worker: a picture each round (the walk moved on by the time gone by, the colours, the cast, the
 *        cache flushed for the DMA), then it waits for the timer to swap it in and hand back the other.
 * @param[in] arg  unused
 */
static void maze3d_task(void *arg)
{
    (void)arg;
    int64_t last_us = esp_timer_get_time();
    while (!mz_quit) {
        if (__atomic_load_n(&mz_ready, __ATOMIC_ACQUIRE)) {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(MZ_WAIT_MS));   /* (the timer swaps, then wakes it) */
            continue;
        }
        const int64_t t0 = esp_timer_get_time();
        int ms = (int)((t0 - last_us) / 1000);
        last_us = t0;
        ms = ms > MZ_MAX_STEP_MS ? MZ_MAX_STEP_MS : ms < 0 ? 0 : ms;
        maze3d_step(ms);
        mz_pulse_ms = (mz_pulse_ms + (uint32_t)ms) % MZ_PULSE_MS;
        make_colours(maze3d_bright());
        maze3d_draw(mz_back, SCR_W, SCR_W, SCR_W, &mz_col);
        esp_cache_msync(mz_back, SCR_W * SCR_W * sizeof(uint16_t), ESP_CACHE_MSYNC_FLAG_DIR_C2M);
        __atomic_store_n(&mz_ready, true, __ATOMIC_RELEASE);
        vTaskDelay(1);                                  /* (a tick at least: the idle task, the watchdog) */
    }
    mz_gone = true;
    vTaskDelete(NULL);
}

/**
 * @brief The timer: a picture the worker has finished swapped in, the other handed back to it.
 * @param[in] t  the timer
 */
static void maze3d_tick(lv_timer_t *t)
{
    (void)t;
    if (!__atomic_load_n(&mz_ready, __ATOMIC_ACQUIRE)) {
        return;
    }
    saver_perf_mark();
    mz_back = saver_pic_swap();
    __atomic_store_n(&mz_ready, false, __ATOMIC_RELEASE);
    xTaskNotifyGive(mz_task);
}

/* (documented in ui_internal.h) */
bool saver_maze3d_start(lv_obj_t *parent)
{
    if (!saver_pic_start(parent) || !(mz_back = saver_pic_back())) {
        saver_maze3d_stop();
        return false;
    }
    maze3d_start(esp_random());
    mz_pulse_ms = 0;
    mz_ready = mz_quit = mz_gone = false;
    if (xTaskCreatePinnedToCore(maze3d_task, "maze3d", 6144, NULL, 1, &mz_task, WORKER_CORE) != pdPASS) {
        mz_task = NULL;
        saver_maze3d_stop();
        return false;
    }
    mz_timer = saver_timer_create(maze3d_tick, MZ_FRAME_MS);
    return true;
}

/* (documented in ui_internal.h) */
void saver_maze3d_stop(void)
{
    if (mz_timer) {
        lv_timer_delete(mz_timer);
        mz_timer = NULL;
    }
    if (mz_task) {                                  /* the worker stops first: it paints the second picture */
        mz_quit = true;
        xTaskNotifyGive(mz_task);
        while (!mz_gone) {
            vTaskDelay(1);
        }
        mz_task = NULL;
    }
    saver_pic_stop();                               /* (its image goes before its memory; both pictures) */
    mz_back = NULL;
}
