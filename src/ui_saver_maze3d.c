/**
 * @file ui_saver_maze3d.c
 * @ingroup ui_sudoku
 * @brief The 3D maze screen saver: a walk through a random maze at eye level (saver_maze3d_core.c), its walls in
 *        3Blue1Brown's blues, panelled (bevelled panels, rivets, a glowing strip), fading into the dark, the
 *        exit's airlock doors in yellow panels, pulsing; at the exit they open on space, the walker floats out
 *        there for two minutes (stars, a banded planet in blue and teal), then a new maze fades in.
 * The painter's task on the worker core (saver_painter_start()) moves the walk on by the time gone by and casts
 * the whole picture into the second picture while LVGL shows the first; then they're swapped, so casting and
 * redrawing overlap.
 */
#include "ui_internal.h"
#include "saver_maze3d_core.h"
#include "esp_timer.h"
#include <math.h>

#define MZ_MAX_STEP_MS  200                     /**< the most a frame moves the walk on (after a stall) */
#define MZ_PULSE_MS     1600                    /**< the exit's glow: a pulse each */
#define MZ_MAP_PX       200                     /**< the minimap's most px a side (a block 3 or 4 px) */

static int64_t mz_last_us;                /**< the last picture's time (0: none yet) */
static uint32_t mz_pulse_ms;              /**< the glow's clock */
static bool mz_shortcut;                  /**< the next start's first maze: straight to the exit (devctl) */
static maze3d_colours_t *mz_col;          /**< the colours, faded (the worker's; ~3 KB, allocated: not internal RAM) */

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
                mz_col->wall[f][s][m] = mat_colour(WALL[f], SV_BLUE_A, m, near, lit);
            }
            mz_col->exit[s][m] = mat_colour(SV_YELLOW_E, SV_YELLOW_A, m, lit * pulse / 255, lit * pulse / 255);
        }
    }
    mz_col->sky_top = saver_pic_mix(0x000000, 0x000000, bright);
    mz_col->sky_mid = saver_pic_mix(0x000000, 0x0A1C24, bright);
    mz_col->floor_mid = saver_pic_mix(0x000000, 0x0E1A1F, bright);
    mz_col->floor_bottom = saver_pic_mix(0x000000, 0x2B4652, bright);
    mz_col->print = saver_pic_mix(0x000000, SV_BLUE_A, bright);
    mz_col->light = saver_pic_mix(0x000000, 0xEAF7FB, bright);
    mz_col->fixture = saver_pic_mix(0x000000, 0x1E2E35, bright);
    mz_col->star = saver_pic_mix(0x000000, 0xF4F8FF, bright);
    mz_col->planet = saver_pic_mix(0x000000, SV_BLUE_D, bright);
    mz_col->planet_band = saver_pic_mix(0x000000, SV_TEAL, bright);
    mz_col->mini_wall = saver_pic_mix(0x000000, SV_BLUE_D, bright);
    mz_col->mini_floor = saver_pic_mix(0x000000, 0x16303A, bright);
    mz_col->mini_trail = saver_pic_mix(0x000000, SV_TEAL, bright * 3 / 5);
    mz_col->mini_exit = saver_pic_mix(0x000000, SV_YELLOW_E, bright);
    mz_col->mini_me = saver_pic_mix(0x000000, 0xFFFFFF, bright);
    mz_col->air = saver_pic_mix(0x000000, SV_BLUE_A, bright);
}

/**
 * @brief A picture (in the painter's task): the walk moved on by the time gone by, the colours, the cast.
 * @param[out] px  the picture
 * @return true (always something new)
 */
static bool maze3d_paint(uint16_t *px)
{
    const int64_t now = esp_timer_get_time();
    int ms = mz_last_us ? (int)((now - mz_last_us) / 1000) : 0;
    mz_last_us = now;
    ms = ms > MZ_MAX_STEP_MS ? MZ_MAX_STEP_MS : ms < 0 ? 0 : ms;
    maze3d_step(ms);
    mz_pulse_ms = (mz_pulse_ms + (uint32_t)ms) % MZ_PULSE_MS;
    make_colours(maze3d_bright());
    maze3d_draw(px, SCR_W, SCR_W, SCR_W, mz_col);
    maze3d_minimap(px, SCR_W, SCR_W - MZ_MAP_PX - 28, 28, MZ_MAP_PX, mz_col);   /* (the top right corner) */
    return true;
}

/* (documented in ui_sudoku.h) */
void saver_maze3d_shortcut(bool on)
{
    mz_shortcut = on;
}

/* (documented in ui_internal.h) */
bool saver_maze3d_start(lv_obj_t *parent)
{
    mz_last_us = 0;
    mz_pulse_ms = 0;
    if (!(mz_col = malloc(sizeof(*mz_col))) || !maze3d_start(esp_random())) {
        saver_maze3d_stop();
        return false;
    }
    if (mz_shortcut) {                              /* (devctl: straight to the exit, once) */
        maze3d_shortcut();
        mz_shortcut = false;
    }
    if (!saver_pic_start(parent) || !saver_painter_start(maze3d_paint, WORKER_CORE, "maze3d", 6144)) {
        saver_maze3d_stop();
        return false;
    }
    return true;
}

/* (documented in ui_internal.h) */
void saver_maze3d_stop(void)
{
    saver_painter_stop();                           /* (its task first: it paints the second picture) */
    saver_pic_stop();                               /* (its image goes before its memory; both pictures) */
    maze3d_free();
    free(mz_col);
    mz_col = NULL;
}
