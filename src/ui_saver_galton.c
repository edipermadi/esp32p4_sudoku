/**
 * @file ui_saver_galton.c
 * @ingroup ui_sudoku
 * @brief The Galton board screen saver: balls in 3Blue1Brown's colours (saver_galton_core.c) dropped through
 *        grey pegs into bins, filling up to the bell curve drawn over them in dim yellow; 30 steps a second.
 *
 * The board (walls, funnel, pegs, dividers, the curve) and the settled balls are kept in a background picture
 * (PSRAM). Each frame the moving balls' boxes are copied back from it and the balls drawn again at their new
 * places, with the savers' pen; a ball that settles is drawn into the background too. When the bins' floor
 * opens, the background goes back to the bare board and all of it is drawn again.
 */
#include "ui_internal.h"
#include "saver_galton_core.h"
#include <math.h>

#define GU_FRAME_MS     (1000 / GT_RATE)        /**< a frame each, ms */
#define GU_CATCH_UP     3                       /**< steps a frame at most, keeping GT_RATE a second */
#define GU_BALL_D       (2 * GT_BALL_R + 1)     /**< a ball's sprite, px a side */
#define GU_PEG_D        (2 * GT_PEG_R + 1)      /**< a peg's sprite, px a side */
#define GU_LINE         0x2C3440                /**< the walls, funnel, dividers and floor */

/** @brief The balls' colours (GT_COLOURS of 3Blue1Brown's). */
static const uint32_t GU_COLOURS[GT_COLOURS] = {SV_BLUE, SV_TEAL, SV_GREEN, SV_YELLOW_E, SV_GOLD, SV_RED, SV_PINK};

static uint16_t *gu_buf;                  /**< the picture (saver_pic_start()) */
static uint16_t *gu_bg;                   /**< the board without its moving balls (SCR_W x SCR_W, PSRAM) */
static uint16_t *gu_ball;                 /**< each colour's ball sprite, GU_BALL_D^2 a colour (0: not in it) */
static uint16_t gu_peg[GU_PEG_D * GU_PEG_D];   /**< the peg sprite (0: not in it) */
static int16_t *gu_was;                   /**< each ball's top left drawn last frame, x then y (-1: not drawn) */
static uint8_t *gu_set;                   /**< each ball: drawn into the background, settled */
static lv_timer_t *gu_timer;              /**< a frame each GU_FRAME_MS */
static uint32_t gu_t0;                    /**< when the clock started, ms (lv_tick) */
static uint32_t gu_done;                  /**< steps run since then */

/**
 * @brief A shaded sphere's sprite: lit from the top left, a highlight; outside the disc 0.
 * @param[out] px  d x d pixels
 * @param[in] r  the radius, px
 * @param[in] rgb  the colour, 0xRRGGBB
 */
static void make_sphere(uint16_t *px, int r, uint32_t rgb)
{
    const int d = 2 * r + 1;
    const float lx = -0.45f, ly = -0.6f, lz = 0.66f;  /* (the light: up, left, towards the viewer) */
    for (int y = 0; y < d; y++) {
        for (int x = 0; x < d; x++) {
            const float nx = (x - r) / (r + 0.5f), ny = (y - r) / (r + 0.5f), q = nx * nx + ny * ny;
            if (q > 1.0f) {
                px[y * d + x] = 0;
                continue;
            }
            const float nz = sqrtf(1.0f - q), lit = nx * lx + ny * ly + nz * lz;
            int u = (int)(255 * (0.35f + 0.65f * (lit > 0 ? lit : 0)));
            uint16_t c = saver_pic_mix(0x000000, rgb, u > 255 ? 255 : u);
            if (lit > 0.93f) {                      /* (the highlight) */
                c = saver_pic_mix(rgb, 0xFFFFFF, (int)((lit - 0.93f) / 0.07f * 200));
            }
            px[y * d + x] = c ? c : 1;              /* (never 0: that's outside) */
        }
    }
}

/**
 * @brief A sprite drawn into a picture (no pen; the caller redraws).
 * @param[out] dst  the picture
 * @param[in] spr  the sprite (0: not in it)
 * @param[in] d  its side, px
 * @param[in] x0  its top left, px
 * @param[in] y0  px
 */
static void blit(uint16_t *dst, const uint16_t *spr, int d, int x0, int y0)
{
    for (int y = 0; y < d; y++) {
        for (int x = 0; x < d; x++) {
            const int px = x0 + x, py = y0 + y;
            if (spr[y * d + x] && (unsigned)px < SCR_W && (unsigned)py < SCR_W) {
                dst[py * SCR_W + px] = spr[y * d + x];
            }
        }
    }
}

/**
 * @brief A sprite drawn with the pen (into the picture shown).
 * @param[in] spr  the sprite (0: not in it)
 * @param[in] d  its side, px
 * @param[in] x0  its top left, px
 * @param[in] y0  px
 */
static void pen_blit(const uint16_t *spr, int d, int x0, int y0)
{
    for (int y = 0; y < d; y++) {
        for (int x = 0; x < d; x++) {
            if (spr[y * d + x]) {
                saver_pen_put(x0 + x, y0 + y, spr[y * d + x]);
            }
        }
    }
}

/**
 * @brief A box of the picture shown put back from the background, with the pen.
 * @param[in] x0  its top left, px
 * @param[in] y0  px
 * @param[in] d  its side, px
 */
static void pen_restore(int x0, int y0, int d)
{
    for (int y = y0; y < y0 + d; y++) {
        for (int x = x0; x < x0 + d; x++) {
            if ((unsigned)x < SCR_W && (unsigned)y < SCR_W) {
                saver_pen_put(x, y, gu_bg[y * SCR_W + x]);
            }
        }
    }
}

/**
 * @brief A filled rectangle in the background.
 * @param[in] x0  left, px
 * @param[in] y0  top, px
 * @param[in] x1  right, px (included)
 * @param[in] y1  bottom, px (included)
 * @param[in] c  the colour (RGB565)
 */
static void bg_rect(int x0, int y0, int x1, int y1, uint16_t c)
{
    for (int y = LV_MAX(y0, 0); y <= LV_MIN(y1, SCR_W - 1); y++) {
        for (int x = LV_MAX(x0, 0); x <= LV_MIN(x1, SCR_W - 1); x++) {
            gu_bg[y * SCR_W + x] = c;
        }
    }
}

/**
 * @brief A line in the background, w px thick (Bresenham, a square a step).
 * @param[in] x0  from, px
 * @param[in] y0  px
 * @param[in] x1  to, px
 * @param[in] y1  px
 * @param[in] w  its thickness, px
 * @param[in] c  the colour (RGB565)
 */
static void bg_line(int x0, int y0, int x1, int y1, int w, uint16_t c)
{
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        bg_rect(x0 - w / 2, y0 - w / 2, x0 - w / 2 + w - 1, y0 - w / 2 + w - 1, c);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/** @brief The bare board drawn into the background: the funnel, walls, pegs, dividers, floor and the curve. */
static void draw_board(void)
{
    memset(gu_bg, 0, SCR_W * SCR_W * sizeof(*gu_bg));
    const uint16_t line = saver_pic_mix(0x000000, GU_LINE, 255);
    const int top = GT_PEG_Y0 - GT_ROW_H;
    bg_line(GT_CX - 80, 12, GT_CX - GT_BALL_R - 3, GT_DROP_Y - GT_BALL_R - 2, 3, line);   /* (the funnel) */
    bg_line(GT_CX + 80, 12, GT_CX + GT_BALL_R + 3, GT_DROP_Y - GT_BALL_R - 2, 3, line);
    bg_rect(GT_CX - GT_HALF - 3, top, GT_CX - GT_HALF - 1, GT_FLOOR + 3, line);           /* (the walls) */
    bg_rect(GT_CX + GT_HALF + 1, top, GT_CX + GT_HALF + 3, GT_FLOOR + 3, line);
    bg_rect(GT_CX - GT_HALF - 3, GT_FLOOR + 1, GT_CX + GT_HALF + 3, GT_FLOOR + 3, line);   /* (the floor) */
    for (int k = -GT_BINS; k <= GT_BINS; k++) {     /* (the dividers, down from the last row's pegs) */
        int x, y;
        if (galton_peg(GT_ROWS - 1, k, &x, &y)) {
            bg_rect(x - 1, y, x, GT_FLOOR, line);
        }
    }
    for (int row = 0; row < GT_ROWS; row++) {
        for (int k = -GT_BINS; k <= GT_BINS; k++) {
            int x, y;
            if (galton_peg(row, k, &x, &y)) {
                blit(gu_bg, gu_peg, GU_PEG_D, x - GT_PEG_R, y - GT_PEG_R);
            }
        }
    }
    const uint16_t curve = saver_pic_mix(0x000000, SV_YELLOW, 150);   /* (the bell curve, dim) */
    int py = -1;
    for (int x = GT_CX - GT_HALF; x <= GT_CX + GT_HALF; x++) {
        const int y = GT_FLOOR - (int)lroundf(galton_expected((float)x));
        for (int yy = py < 0 ? y : LV_MIN(py, y); yy <= (py < 0 ? y : LV_MAX(py, y)); yy++) {
            bg_rect(x, yy, x, yy + 1, curve);       /* (joined to the last column's, 2 px) */
        }
        py = y;
    }
}

/** @brief Everything drawn again: the background copied to the picture, the moving balls on it, all redrawn. */
static void draw_all(void)
{
    memcpy(gu_buf, gu_bg, SCR_W * SCR_W * sizeof(*gu_buf));
    int n;
    const gt_ball_t *b = galton_balls(&n);
    for (int i = 0; i < GT_BALLS; i++) {
        gu_was[2 * i] = -1;
    }
    for (int i = 0; i < n; i++) {
        if (b[i].where != GT_GONE && b[i].where != GT_SETTLED) {
            const int x = (int)lroundf(b[i].x) - GT_BALL_R, y = (int)lroundf(b[i].y) - GT_BALL_R;
            blit(gu_buf, gu_ball + b[i].colour * GU_BALL_D * GU_BALL_D, GU_BALL_D, x, y);
            gu_was[2 * i] = (int16_t)x;
            gu_was[2 * i + 1] = (int16_t)y;
        }
    }
    saver_pic_flush(0, SCR_W - 1);
    saver_pic_redraw(0, 0, SCR_W - 1, SCR_W - 1);
}

/**
 * @brief A frame: the steps due (GT_RATE a second, GU_CATCH_UP at most), then the balls drawn.
 * @param[in] t  the timer (NULL: the first frame, all of it)
 */
static void galton_tick(lv_timer_t *t)
{
    int ev = 0;
    if (t) {
        const uint32_t due = lv_tick_elaps(gu_t0) * GT_RATE / 1000;
        int n = due > gu_done ? (int)(due - gu_done) : 0;
        if (n > GU_CATCH_UP) {                      /* (far behind: the clock let go of the lost ones) */
            gu_done = due - GU_CATCH_UP;
            n = GU_CATCH_UP;
        }
        for (int k = 0; k < n; k++) {
            ev |= galton_step();
        }
        gu_done += n;
    }
    saver_perf_mark();
    if (!t || (ev & (GT_EV_OPEN | GT_EV_RESTART))) {
        if (ev & GT_EV_OPEN || !t) {
            draw_board();                           /* (the settled balls leave the background) */
            memset(gu_set, 0, GT_BALLS);
        }
        draw_all();
        return;
    }
    int n;
    const gt_ball_t *b = galton_balls(&n);
    saver_pen_begin();
    for (int i = 0; i < n; i++) {                   /* (where they were: the background back) */
        if (gu_was[2 * i] >= 0) {
            pen_restore(gu_was[2 * i], gu_was[2 * i + 1], GU_BALL_D);
            gu_was[2 * i] = -1;
        }
    }
    for (int i = 0; i < n; i++) {
        if (b[i].where == GT_GONE || (b[i].where == GT_SETTLED && gu_set[i])) {
            continue;
        }
        const uint16_t *spr = gu_ball + b[i].colour * GU_BALL_D * GU_BALL_D;
        const int x = (int)lroundf(b[i].x) - GT_BALL_R, y = (int)lroundf(b[i].y) - GT_BALL_R;
        if (b[i].where == GT_SETTLED) {             /* (settled: into the background too, for good) */
            blit(gu_bg, spr, GU_BALL_D, x, y);
            gu_set[i] = 1;
        } else {
            gu_was[2 * i] = (int16_t)x;
            gu_was[2 * i + 1] = (int16_t)y;
        }
        pen_blit(spr, GU_BALL_D, x, y);
    }
    saver_pen_end();
}

/* (documented in ui_internal.h) */
bool saver_galton_start(lv_obj_t *parent)
{
    if (!gu_bg) {
        gu_bg = malloc(SCR_W * SCR_W * sizeof(*gu_bg));
        gu_ball = malloc(GT_COLOURS * GU_BALL_D * GU_BALL_D * sizeof(*gu_ball));
        gu_was = malloc(2 * GT_BALLS * sizeof(*gu_was));
        gu_set = malloc(GT_BALLS);
    }
    if (!gu_bg || !gu_ball || !gu_was || !gu_set || !galton_start(esp_random())
            || !(gu_buf = saver_pic_start(parent))) {
        saver_galton_stop();
        return false;
    }
    for (int c = 0; c < GT_COLOURS; c++) {
        make_sphere(gu_ball + c * GU_BALL_D * GU_BALL_D, GT_BALL_R, GU_COLOURS[c]);
    }
    make_sphere(gu_peg, GT_PEG_R, 0x8A8F98);
    gu_t0 = lv_tick_get();
    gu_done = 0;
    galton_tick(NULL);
    gu_timer = saver_timer_create(galton_tick, GU_FRAME_MS);
    return true;
}

/* (documented in ui_internal.h) */
void saver_galton_stop(void)
{
    if (gu_timer) {
        lv_timer_delete(gu_timer);
        gu_timer = NULL;
    }
    if (gu_buf) {
        saver_pic_stop();                           /* (its image goes before its memory) */
        gu_buf = NULL;
    }
    free(gu_bg);
    free(gu_ball);
    free(gu_was);
    free(gu_set);
    gu_bg = NULL;
    gu_ball = NULL;
    gu_was = NULL;
    gu_set = NULL;
    galton_free();
}
