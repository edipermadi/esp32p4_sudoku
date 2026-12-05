/**
 * @file ui_saver_hourglass.c
 * @ingroup ui_sudoku
 * @brief The hourglass screen saver: sand (saver_hourglass_core.c) in layers of 3Blue1Brown's gold, yellow and
 *        red, each grain a 4 x 4 px square of its layer's shade, in a dim blue glass between two plates. The top
 *        bulb drains in about 50 s (HG_RATE steps a second); then the glass waits for the next minute on the
 *        clock and turns over as it begins, a minute timer (without the clock: 3 s after it drains).
 *
 * Each frame runs the steps due by the clock and draws the cells they changed with the savers' pen; turned over,
 * all of it is written again.
 */
#include "ui_internal.h"
#include "saver_hourglass_core.h"

#define HU_FRAME_MS     33                      /**< a frame each, ms */
#define HU_CATCH_UP     4                       /**< frames' worth of steps at most, keeping HG_RATE a second */
#define HU_CELL         (SCR_W / HG_N)          /**< a cell's square, px */
#define HU_WAIT_MS      3000                    /**< drained, without the clock: turned over after this */
#define HU_POST         (HG_BULB_W + 5)         /**< the posts' columns from the middle, cells */

/** @brief The sand's layers' colours, in turn. */
static const uint32_t HU_BANDS[3] = {SV_GOLD, SV_YELLOW_E, SV_RED_E};

static uint16_t *hu_buf;                  /**< the picture (saver_pic_start()) */
static uint16_t hu_sand[1 + HG_BANDS * HG_SHADES];   /**< each grain value's colour (RGB565) */
static uint16_t hu_glass;                 /**< the glass's outline */
static uint16_t hu_wood;                  /**< the plates and posts */
static lv_timer_t *hu_timer;              /**< a frame each HU_FRAME_MS */
static uint32_t hu_t0;                    /**< when the steps' clock started, ms (lv_tick) */
static uint32_t hu_done;                  /**< steps run since then */
static bool hu_drained;                   /**< the top bulb is empty and the sand still: waiting to turn over */
static uint32_t hu_drained_at;            /**< when it was, ms (lv_tick) */
static int hu_minute;                     /**< the minute on the clock then (-1: no clock) */

/**
 * @brief A cell's colour: its grain's, or the glass's outline, the plates and posts, or black.
 * @param[in] x  column
 * @param[in] y  row
 * @return the colour (RGB565)
 */
static uint16_t cell_colour(int x, int y)
{
    const uint8_t c = hourglass_cell(x, y);
    if (c != HG_GLASS) {
        return c == HG_EMPTY ? 0 : hu_sand[c];
    }
    const int dx = abs(x - HG_N / 2);
    if ((y >= HG_TOP - 4 && y < HG_TOP - 1) || (y > HG_BOTTOM + 1 && y <= HG_BOTTOM + 4)) {
        return dx <= HU_POST + 3 ? hu_wood : 0;     /* (the plates) */
    }
    if (y >= HG_TOP - 1 && y <= HG_BOTTOM + 1 && (dx == HU_POST || dx == HU_POST + 1)) {
        return hu_wood;                             /* (the posts) */
    }
    for (int k = -1; k <= 1; k++) {                 /* (next to the inside: the glass) */
        const int w = hourglass_half_width(y + k);
        if (w >= 0 && dx <= w + 1 && y + k >= 0 && y + k < HG_N) {
            return hu_glass;
        }
    }
    return 0;
}

/** @brief Every cell written straight into the picture, row after row, then all of it redrawn. */
static void fill_all(void)
{
    uint16_t *p = hu_buf;
    for (int y = 0; y < HG_N; y++) {
        uint16_t *row = p;
        for (int x = 0; x < HG_N; x++) {
            const uint16_t c = cell_colour(x, y);
            for (int k = 0; k < HU_CELL; k++) {
                *p++ = c;
            }
        }
        for (int r = 1; r < HU_CELL; r++) {
            memcpy(p, row, SCR_W * sizeof(*p));
            p += SCR_W;
        }
    }
    saver_pic_flush(0, SCR_W - 1);
    saver_pic_redraw(0, 0, SCR_W - 1, SCR_W - 1);
}

/**
 * @brief The minute on the clock.
 * @return 0..59, or -1 without the clock
 */
static int clock_minute(void)
{
    const time_t now = time(NULL);
    if (!CLOCK_VALID(now)) {
        return -1;
    }
    struct tm tm;
    localtime_r(&now, &tm);
    return tm.tm_min;
}

/**
 * @brief A frame: the steps due, or the wait for the next minute and the turn; the changed cells drawn.
 * @param[in] t  the timer (NULL: the first frame, all of it)
 */
static void hourglass_tick(lv_timer_t *t)
{
    bool all = !t;
    if (t && hu_drained) {
        const int m = clock_minute();
        if ((hu_minute >= 0 && m != hu_minute) || (hu_minute < 0 && lv_tick_elaps(hu_drained_at) >= HU_WAIT_MS)) {
            hourglass_flip();                       /* (a new minute: turned over) */
            hourglass_changes_clear();
            hu_drained = false;
            hu_t0 = lv_tick_get();
            hu_done = 0;
            all = true;
        }
    } else if (t) {
        const uint32_t due = lv_tick_elaps(hu_t0) * HG_RATE / 1000;
        int n = due > hu_done ? (int)(due - hu_done) : 0;
        const int most = HU_CATCH_UP * HU_FRAME_MS * HG_RATE / 1000 + 1;
        if (n > most) {                             /* (far behind: the clock let go of the lost ones) */
            hu_done = due - (uint32_t)most;
            n = most;
        }
        for (int k = 0; k < n && !hu_drained; k++) {
            if (!hourglass_step() && !hourglass_above()) {
                hu_drained = true;                  /* (all of it down and still) */
                hu_drained_at = lv_tick_get();
                hu_minute = clock_minute();
            }
        }
        hu_done += n;
    }
    saver_perf_mark();
    if (all) {
        fill_all();
    } else {
        int n;
        const uint16_t *chg = hourglass_changes(&n);
        saver_pen_begin();
        for (int k = 0; k < n; k++) {
            const int x = chg[k] % HG_N, y = chg[k] / HG_N;
            saver_pen_square(x * HU_CELL, y * HU_CELL, HU_CELL, cell_colour(x, y));
        }
        saver_pen_end();
    }
    hourglass_changes_clear();
}

/* (documented in ui_internal.h) */
bool saver_hourglass_start(lv_obj_t *parent)
{
    if (!hourglass_start(esp_random()) || !(hu_buf = saver_pic_start(parent))) {
        saver_hourglass_stop();
        return false;
    }
    hu_sand[0] = 0;
    for (int b = 0; b < HG_BANDS; b++) {
        for (int s = 0; s < HG_SHADES; s++) {       /* (a layer's shades: 65 to 100 % bright) */
            hu_sand[1 + b * HG_SHADES + s] = saver_pic_mix(0x000000, HU_BANDS[b % 3], 165 + s * 30);
        }
    }
    hu_glass = saver_pic_mix(0x000000, SV_BLUE_E, 150);
    hu_wood = saver_pic_mix(0x000000, 0x8A6A4A, 140);
    hu_drained = false;
    hu_t0 = lv_tick_get();
    hu_done = 0;
    hourglass_tick(NULL);
    hu_timer = saver_timer_create(hourglass_tick, HU_FRAME_MS);
    return true;
}

/* (documented in ui_internal.h) */
void saver_hourglass_stop(void)
{
    if (hu_timer) {
        lv_timer_delete(hu_timer);
        hu_timer = NULL;
    }
    if (hu_buf) {
        saver_pic_stop();                           /* (its image goes before its memory) */
        hu_buf = NULL;
    }
    hourglass_free();
}
