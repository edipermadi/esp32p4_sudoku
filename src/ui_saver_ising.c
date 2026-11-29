/**
 * @file ui_saver_ising.c
 * @ingroup ui_sudoku
 * @brief The Ising magnet screen saver: a magnet's tiny magnets (saver_ising_core.c), each a 4 x 4 px square, up in
 *        3Blue1Brown's blue, down in its gold (both dimmed), 25 sweeps a second while the temperature goes round
 *        its cycle: cold domains growing and merging, the fractal patches of the critical temperature, hot noise.
 *
 * Each frame runs the sweeps due by the clock (the scattered flips make each frame a whole-screen redraw, some
 * 14 a second, so two a frame mostly). A few flipped spins are drawn again with the savers' pen (ui_saver_pic.c);
 * many (hot), the whole picture is written again in order and redrawn.
 */
#include "ui_internal.h"
#include "saver_ising_core.h"

#define IS_FRAME_MS     (1000 / ISING_RATE)     /**< a frame each, ms (asked: a whole-screen redraw takes some 65) */
#define IS_CATCH_UP     3                       /**< sweeps a frame at most, keeping ISING_RATE a second */
#define IS_CELL         (SCR_W / ISING_N)       /**< a spin's square, px */
#define IS_BRIGHT       150                     /**< the colours' brightness, 0..255 (a whole screen of them) */
#define IS_MANY         (ISING_SPINS / 100)     /**< flipped spins from which the whole picture is written again (even
                                                     1%, scattered, dirty every pen tile: one whole redraw is faster) */

static uint16_t *is_buf;                  /**< the picture (saver_pic_start(); drawn on with the pen) */
static uint16_t is_col[2];                /**< down, up (RGB565) */
static lv_timer_t *is_timer;              /**< a frame each IS_FRAME_MS */
static uint32_t is_t0;                    /**< when the cycle's clock started, ms (lv_tick) */
static uint32_t is_done;                  /**< sweeps run since then */

/**
 * @brief A spin's square drawn.
 * @param[in] i  the spin, y * ISING_N + x
 */
static void draw_spin(int i)
{
    const int x = i % ISING_N, y = i / ISING_N;
    saver_pen_square(x * IS_CELL, y * IS_CELL, IS_CELL, is_col[ising_spin(x, y) > 0]);
}

/** @brief Every spin written straight into the picture, row after row in order (a cache-friendly sweep through
 *         PSRAM: scattered squares cost far more), then all of it redrawn. */
static void fill_all(void)
{
    uint16_t *p = is_buf;
    for (int y = 0; y < ISING_N; y++) {
        uint16_t *row = p;
        for (int x = 0; x < ISING_N; x++) {         /* (the spin row's first pixel row) */
            const uint16_t c = is_col[ising_spin(x, y) > 0];
            for (int k = 0; k < IS_CELL; k++) {
                *p++ = c;
            }
        }
        for (int r = 1; r < IS_CELL; r++) {         /* (its other pixel rows: copies) */
            memcpy(p, row, SCR_W * sizeof(*p));
            p += SCR_W;
        }
    }
    saver_pic_flush(0, SCR_W - 1);
    saver_pic_redraw(0, 0, SCR_W - 1, SCR_W - 1);
}

/**
 * @brief A frame: the sweeps due (ISING_RATE a second, IS_CATCH_UP at most) or a new cycle, the spins they flipped
 *        (or all of them) drawn.
 * @param[in] t  the timer (NULL: the first frame, all of them)
 */
static void ising_tick(lv_timer_t *t)
{
    bool all = !t;
    if (t) {
        const uint32_t due = lv_tick_elaps(is_t0) * ISING_RATE / 1000;
        int n = due > is_done ? (int)(due - is_done) : 1;
        if (n > IS_CATCH_UP) {                      /* (far behind: the clock let go of the lost ones) */
            is_done = due - IS_CATCH_UP;
            n = IS_CATCH_UP;
        }
        for (int k = 0; k < n && !all; k++) {
            all = ising_step();
        }
        is_done += n;
    }
    int n;
    const uint16_t *chg = ising_changes(&n);
    saver_perf_mark();
    if (all || n >= IS_MANY) {                      /* (many: about every tile changes, so all at once, no pen) */
        fill_all();
    } else {
        saver_pen_begin();
        for (int k = 0; k < n; k++) {
            draw_spin(chg[k]);
        }
        saver_pen_end();
    }
    ising_changes_clear();
}

/* (documented in ui_internal.h) */
bool saver_ising_start(lv_obj_t *parent)
{
    if (!ising_start(esp_random()) || !(is_buf = saver_pic_start(parent))) {
        saver_ising_stop();
        return false;
    }
    is_col[0] = saver_pic_mix(0x000000, SV_GOLD, IS_BRIGHT);
    is_col[1] = saver_pic_mix(0x000000, SV_BLUE, IS_BRIGHT);
    is_t0 = lv_tick_get();
    is_done = 0;
    ising_tick(NULL);
    is_timer = saver_timer_create(ising_tick, IS_FRAME_MS);
    return true;
}

/* (documented in ui_internal.h) */
void saver_ising_stop(void)
{
    if (is_timer) {
        lv_timer_delete(is_timer);
        is_timer = NULL;
    }
    if (is_buf) {
        saver_pic_stop();                           /* (its image goes before its memory) */
        is_buf = NULL;
    }
    ising_free();
}
