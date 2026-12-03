/**
 * @file ui_saver_cloth.c
 * @ingroup ui_sudoku
 * @brief The cloth screen saver: a built-in puzzle's board as a sheet of cloth (saver_cloth_core.c) hung from its
 *        top edge and blown by a gusting wind, the grid in 3Blue1Brown's blues (the box lines pale and thick),
 *        the given digits in its yellow, lit by a light up to the left, darker where the cloth's back shows.
 *        After 90 seconds the pins let go and the cloth blows away; the next puzzle's cloth fades in.
 *
 * The digits are strokes in a cell's own coordinates, mapped through the cloth (cloth_map()), so they bend and
 * stretch with it and show mirrored from the back. Each frame the last frame's lines are painted black and the
 * new ones drawn with the savers' pen (ui_saver_pic.c), which redraws only what changed: the back first, so the
 * front is on top.
 */
#include "ui_internal.h"
#include "saver_cloth_core.h"
#include "puzzles.h"

#define CL_FRAME_MS     (1000 / CLOTH_FPS)      /**< a frame each, ms */
#define CL_SHADES       16                      /**< each tone's shades, dark to lit */
#define CL_FADE         25                      /**< frames a new cloth takes to fade in (1 s) */
#define CL_THIN         2                       /**< the cell lines' width, px */
#define CL_THICK        4                       /**< the box lines' (and the frame's), px */
#define CL_DIGIT_W      3                       /**< the digits' strokes, px */
#define CL_SEGS         2048                    /**< lines drawn a frame, at most (540 grid + 81 x 16 digit) */
#define GL_END          (-2)                    /**< a glyph's end */
#define GL_LIFT         (-1)                    /**< the pen lifted (a new stroke) */

/** @brief The tones: grid, box lines and digits, front and back. */
enum { T_THIN, T_BOX, T_DIGIT, T_TONES_FRONT, T_THIN_BACK = T_TONES_FRONT, T_BOX_BACK, T_DIGIT_BACK, T_TONES };

/** @brief Each tone's lit colour, 0xRRGGBB. */
static const uint32_t CL_TONE[T_TONES] = {SV_BLUE, SV_BLUE_A, SV_YELLOW, SV_BLUE_E, SV_BLUE_D, SV_GOLD};

/**
 * @brief The digits 1 to 9 as strokes: x, y pairs on a 9 x 13 grid (0..8 across, 0..12 down) placed in the middle
 *        of a cell, GL_LIFT between strokes, GL_END at the end.
 */
static const int8_t CL_GLYPH[9][34] = {
    {2, 2, 4, 0, 4, 12, GL_LIFT, 2, 12, 6, 12, GL_END},
    {0, 2, 2, 0, 6, 0, 8, 2, 8, 4, 0, 12, 8, 12, GL_END},
    {0, 0, 8, 0, 4, 5, 6, 5, 8, 7, 8, 10, 6, 12, 2, 12, 0, 10, GL_END},
    {6, 12, 6, 0, 0, 8, 8, 8, GL_END},
    {8, 0, 0, 0, 0, 5, 6, 5, 8, 7, 8, 10, 6, 12, 2, 12, 0, 10, GL_END},
    {7, 0, 4, 0, 1, 3, 0, 6, 0, 10, 2, 12, 6, 12, 8, 10, 8, 7, 6, 5, 2, 5, 0, 7, GL_END},
    {0, 0, 8, 0, 3, 12, GL_END},
    {2, 6, 0, 4, 0, 2, 2, 0, 6, 0, 8, 2, 8, 4, 6, 6, 2, 6, 0, 8, 0, 10, 2, 12, 6, 12, 8, 10, 8, 8, 6, 6, GL_END},
    {1, 12, 4, 12, 7, 9, 8, 6, 8, 2, 6, 0, 2, 0, 0, 2, 0, 5, 2, 7, 6, 7, 8, 5, GL_END},
};

/** @brief A line as drawn: where, how wide, which colour. */
typedef struct {
    int16_t x0, y0, x1, y1;               /**< px */
    uint8_t w;                            /**< px */
    uint16_t c;                           /**< RGB565 */
} seg_t;

static uint16_t *cl_buf;                  /**< the picture (saver_pic_start(); drawn on with the pen) */
static seg_t *cl_seg;                     /**< the lines as last drawn (CL_SEGS) */
static int cl_seg_n;                      /**< how many */
static uint16_t cl_shade[T_TONES][CL_SHADES];   /**< each tone's shades, RGB565 */
static uint8_t cl_digits[81];             /**< the puzzle's givens, row by row (0: empty) */
static int cl_age;                        /**< frames since this cloth was hung */
static lv_timer_t *cl_timer;              /**< a frame each CL_FRAME_MS */

/** @brief Each tone's shades, from near black to its full colour. */
static void make_colors(void)
{
    for (int t = 0; t < T_TONES; t++) {
        for (int s = 0; s < CL_SHADES; s++) {
            cl_shade[t][s] = saver_pic_mix(0x000000, CL_TONE[t], 24 + s * (255 - 24) / (CL_SHADES - 1));
        }
    }
}

/**
 * @brief A colour for a bit of cloth.
 * @param[in] tone  its tone if the front shows (T_THIN, T_BOX or T_DIGIT)
 * @param[in] light  as cloth_node() gives it (minus: the back shows)
 * @return the colour, RGB565
 */
static uint16_t shade(int tone, float light)
{
    if (light < 0) {
        tone += T_TONES_FRONT;
        light = -light;
    }
    if (cl_age < CL_FADE) {
        light = light * (float)(cl_age + 1) / CL_FADE;
    }
    int s = (int)(light * (CL_SHADES - 1) + 0.5f);
    return cl_shade[tone][s < 0 ? 0 : s >= CL_SHADES ? CL_SHADES - 1 : s];
}

/**
 * @brief Adds a line to the frame's list.
 * @param[in] x0  from, px
 * @param[in] y0  px
 * @param[in] x1  to, px
 * @param[in] y1  px
 * @param[in] w  its width, px
 * @param[in] c  its colour, RGB565
 */
static void add(float x0, float y0, float x1, float y1, int w, uint16_t c)
{
    if (cl_seg_n >= CL_SEGS) {
        return;
    }
    const float lo = -100, hi = CLOTH_W + 100;    /* (far off the screen: not drawn) */
    if ((x0 < lo && x1 < lo) || (x0 > hi && x1 > hi) || (y0 < lo && y1 < lo) || (y0 > hi && y1 > hi)) {
        return;
    }
    seg_t *s = &cl_seg[cl_seg_n++];
    s->x0 = (int16_t)LV_CLAMP(-2000, x0, 2000);
    s->y0 = (int16_t)LV_CLAMP(-2000, y0, 2000);
    s->x1 = (int16_t)LV_CLAMP(-2000, x1, 2000);
    s->y1 = (int16_t)LV_CLAMP(-2000, y1, 2000);
    s->w = (uint8_t)w;
    s->c = c;
}

/**
 * @brief The grid's lines whose cloth faces one way.
 * @param[in] back  the ones whose back shows (else the front's)
 */
static void add_grid(bool back)
{
    for (int box = 0; box < 2; box++) {             /* (the thin ones first: the box lines on top) */
        for (int dir = 0; dir < 2; dir++) {         /* (0: down the columns, 1: along the rows) */
            for (int k = 0; k <= 9; k++) {
                if ((k % 3 == 0) != box) {
                    continue;
                }
                for (int s = 0; s < CLOTH_N - 1; s++) {
                    int i0 = dir ? s : k * CLOTH_SUB, j0 = dir ? k * CLOTH_SUB : s;
                    int i1 = dir ? s + 1 : i0, j1 = dir ? j0 : s + 1;
                    float x0, y0, l0, x1, y1, l1;
                    cloth_node(i0, j0, &x0, &y0, &l0);
                    cloth_node(i1, j1, &x1, &y1, &l1);
                    float l = (l0 + l1) / 2;
                    if ((l < 0) == back) {
                        add(x0, y0, x1, y1, box ? CL_THICK : CL_THIN, shade(box ? T_BOX : T_THIN, l));
                    }
                }
            }
        }
    }
}

/**
 * @brief The digits whose cloth faces one way.
 * @param[in] back  the ones whose back shows (else the front's)
 */
static void add_digits(bool back)
{
    for (int c = 0; c < 81; c++) {
        if (!cl_digits[c]) {
            continue;
        }
        int col = c % 9, row = c / 9;
        float cx, cy, l;
        cloth_node(col * CLOTH_SUB + CLOTH_SUB / 2, row * CLOTH_SUB + CLOTH_SUB / 2, &cx, &cy, &l);
        if ((l < 0) != back) {
            continue;
        }
        uint16_t colour = shade(T_DIGIT, l);
        const int8_t *g = CL_GLYPH[cl_digits[c] - 1];
        bool lifted = true;
        float px = 0, py = 0;
        while (*g != GL_END) {
            if (*g == GL_LIFT) {
                lifted = true;
                g++;
                continue;
            }
            float x, y;                             /* (the 9 x 13 grid: 0.4 of a cell wide, 0.6 high) */
            cloth_map(col + 0.3f + g[0] * 0.05f, row + 0.2f + g[1] * 0.05f, &x, &y);
            g += 2;
            if (!lifted) {
                add(px, py, x, y, CL_DIGIT_W, colour);
            }
            lifted = false;
            px = x;
            py = y;
        }
    }
}

/** @brief Draws the lines as listed, in black (erasing them). */
static void erase(void)
{
    for (int k = 0; k < cl_seg_n; k++) {
        const seg_t *s = &cl_seg[k];
        saver_pen_line(s->x0, s->y0, s->x1, s->y1, s->w, 0);
    }
}

/** @brief A new cloth: a random built-in puzzle's givens on it. */
static void hang(void)
{
    puzzle_load((uint16_t)(esp_random() % PUZZLE_COUNT), cl_digits);
    cloth_start(esp_random());
    cl_age = 0;
}

/**
 * @brief A frame: the cloth moves on (or the next is hung), the old lines are erased and the new drawn, what
 *        changed redrawn.
 * @param[in] t  the timer (NULL: the first frame)
 */
static void cloth_tick(lv_timer_t *t)
{
    if (t) {
        if (cloth_step()) {
            hang();
        } else {
            cl_age++;
        }
    }
    saver_perf_mark();
    saver_pen_begin();
    erase();
    cl_seg_n = 0;
    add_grid(true);
    add_digits(true);
    add_grid(false);
    add_digits(false);
    for (int k = 0; k < cl_seg_n; k++) {
        const seg_t *s = &cl_seg[k];
        saver_pen_line(s->x0, s->y0, s->x1, s->y1, s->w, s->c);
    }
    saver_pen_end();
}

/* (documented in ui_internal.h) */
bool saver_cloth_start(lv_obj_t *parent)
{
    if (!cl_seg) {
        cl_seg = malloc(CL_SEGS * sizeof(*cl_seg));
    }
    if (!cl_seg || !cloth_start(1) || !(cl_buf = saver_pic_start(parent))) {
        saver_cloth_stop();
        return false;
    }
    make_colors();
    cl_seg_n = 0;
    hang();
    cloth_tick(NULL);
    cl_timer = saver_timer_create(cloth_tick, CL_FRAME_MS);
    return true;
}

/* (documented in ui_internal.h) */
void saver_cloth_stop(void)
{
    if (cl_timer) {
        lv_timer_delete(cl_timer);
        cl_timer = NULL;
    }
    if (cl_buf) {
        saver_pic_stop();                           /* (its image goes before its memory) */
        cl_buf = NULL;
    }
    free(cl_seg);
    cl_seg = NULL;
    cl_seg_n = 0;
    cloth_free();
}
