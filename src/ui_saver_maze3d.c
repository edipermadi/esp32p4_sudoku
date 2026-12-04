/**
 * @file ui_saver_maze3d.c
 * @ingroup ui_sudoku
 * @brief The 3D maze screen saver: a walk through a random maze at eye level (saver_maze3d_core.c), its walls in
 *        3Blue1Brown's blues fading into the dark, pale lines where the blocks meet, the exit's wall glowing
 *        yellow; at the exit the picture fades out and a new maze fades in.
 * Each frame the walker moves on by the time gone by and the whole picture is cast again (a ray a column) and
 * redrawn.
 */
#include "ui_internal.h"
#include "saver_maze3d_core.h"
#include "esp_timer.h"
#include <math.h>

#define MZ_FRAME_MS     40                      /**< a frame each, ms (asked: a full-screen frame takes some 80) */
#define MZ_MAX_STEP_MS  200                     /**< the most a frame moves the walk on (after a stall) */
#define MZ_PULSE_MS     1600                    /**< the exit's glow: a pulse each */

static uint16_t *mz_buf;                  /**< the picture (saver_pic_start()) */
static lv_timer_t *mz_timer;              /**< a frame each MZ_FRAME_MS */
static int64_t mz_last_us;                /**< the last frame's time */
static uint32_t mz_pulse_ms;              /**< the glow's clock */
static maze3d_colours_t mz_col;           /**< the colours, faded */

/**
 * @brief The colours at a brightness: each wall colour from near to far into the dark, the exit's glow
 *        pulsing.
 * @param[in] bright  0..255 (the fades)
 */
static void make_colours(int bright)
{
    static const uint32_t WALL[2] = {SV_BLUE, SV_BLUE_D};
    const int glow = 160 + (int)(95 * (1.0f + sinf(mz_pulse_ms * 6.2831853f / MZ_PULSE_MS)) / 2);
    for (int s = 0; s < MAZE3D_SHADES; s++) {
        const float u = 1.0f - (float)s / (MAZE3D_SHADES - 1);                    /* 1 near .. 0 far */
        const int near = (int)(bright * (0.06f + 0.84f * u * u));    /* (falling faster near: a fog) */
        for (int f = 0; f < 2; f++) {
            mz_col.wall[f][s] = saver_pic_mix(0x000000, WALL[f], near);
        }
        mz_col.edge[s] = saver_pic_mix(0x000000, SV_BLUE_A, near);
        const int lit = (int)(bright * (0.55f + 0.45f * u));               /* (the glow cuts through the fog) */
        mz_col.exit[s] = saver_pic_mix(0x000000, SV_YELLOW, lit * glow / 255);
    }
    mz_col.sky_top = saver_pic_mix(0x000000, 0x000000, bright);
    mz_col.sky_mid = saver_pic_mix(0x000000, 0x0A1C24, bright);
    mz_col.floor_mid = saver_pic_mix(0x000000, 0x0E1A1F, bright);
    mz_col.floor_bottom = saver_pic_mix(0x000000, 0x2B4652, bright);
}

/**
 * @brief A frame: the walk moved on by the time gone by, the picture cast and redrawn.
 * @param[in] t  the timer (NULL: the first frame)
 */
static void maze3d_tick(lv_timer_t *t)
{
    (void)t;
    const int64_t now = esp_timer_get_time();
    int ms = (int)((now - mz_last_us) / 1000);
    mz_last_us = now;
    ms = ms > MZ_MAX_STEP_MS ? MZ_MAX_STEP_MS : ms < 0 ? 0 : ms;
    maze3d_step(ms);
    mz_pulse_ms = (mz_pulse_ms + (uint32_t)ms) % MZ_PULSE_MS;
    make_colours(maze3d_bright());
    saver_perf_mark();
    maze3d_draw(mz_buf, SCR_W, SCR_W, SCR_W, &mz_col);
    saver_pic_flush(0, SCR_W - 1);
    saver_pic_redraw(0, 0, SCR_W - 1, SCR_W - 1);
}

/* (documented in ui_internal.h) */
bool saver_maze3d_start(lv_obj_t *parent)
{
    if (!(mz_buf = saver_pic_start(parent))) {
        saver_maze3d_stop();
        return false;
    }
    maze3d_start(esp_random());
    mz_last_us = esp_timer_get_time();
    mz_pulse_ms = 0;
    maze3d_tick(NULL);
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
    if (mz_buf) {
        saver_pic_stop();                           /* (its image goes before its memory) */
        mz_buf = NULL;
    }
}
