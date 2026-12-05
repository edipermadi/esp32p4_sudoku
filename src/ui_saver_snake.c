/**
 * @file ui_saver_snake.c
 * @ingroup ui_sudoku
 * @brief The snake screen saver: a snake on a 16 x 16 grid eating emoji fruit and vegetables (saver_snake_core.c), drawn with
 *        LVGL: the grid and the snake in one object's draw (only the cells a step changes redrawn), the fruit an
 *        emoji image popping up at each new cell. Faster as it grows; when it fills the grid it turns gold for a
 *        moment, the head dead (crossed eyes, a wavy mouth), and a new snake starts.
 */
#include "ui_internal.h"
#include "saver_snake_core.h"
#include "avatars.h"
#include "avatar_store.h"
#include "avatar_search_core.h"
#include "esp_random.h"

#define SN_CELL      (SCR_W / SNAKE_N)  /**< a cell, px (45) */
#define SN_INSET     5                  /**< a segment's margin in its cell, px */
#define SN_SLOW_MS   140                /**< a step at the start, ms */
#define SN_FAST_MS   30                 /**< ... when the snake fills the grid (faster as it grows) */
#define SN_SHORTCUT_LEFT 4           /**< saver_snake_shortcut(): the cells short of full it starts */
#define SN_FULL_MS   5000               /**< the full snake shown (gold), ms, before a new one */
#define SN_FRUIT_PX  38                 /**< a fruit's emoji, px */
#define SN_FRUITS    38                 /**< the fruit and vegetable emoji: grapes .. brown mushroom, in a row in the set */
#define SN_BG        0x0B1216           /**< the grid's cells */
#define SN_BG2       0x0F181D           /**< ... every other one */

static lv_obj_t *sn_area;                /**< the grid (its draw: the snake) */
static lv_obj_t *sn_fruit;               /**< the fruit's emoji (or a red dot without the emoji) */
static lv_timer_t *sn_timer;             /**< the steps */
static uint32_t sn_full_since;           /**< when it filled the grid (0: it hasn't) */
static bool sn_shortcut;                 /**< the next start's first snake: nearly full (devctl) */
static int sn_first_fruit = -2;          /**< the first fruit's avatar ("grapes"), -1: not in the set, -2: not looked */

/**
 * @brief A cell's area on the screen.
 * @param[in] x  its column
 * @param[in] y  its row
 * @param[in] inset  px in from its edges
 * @param[out] a  gets it
 */
static void cell_area(int x, int y, int inset, lv_area_t *a)
{
    lv_area_t co;
    lv_obj_get_coords(sn_area, &co);
    a->x1 = co.x1 + x * SN_CELL + inset;
    a->y1 = co.y1 + y * SN_CELL + inset;
    a->x2 = co.x1 + (x + 1) * SN_CELL - 1 - inset;
    a->y2 = co.y1 + (y + 1) * SN_CELL - 1 - inset;
}

/**
 * @brief A filled rectangle.
 * @param[in] layer  where
 * @param[in] a  its area
 * @param[in] radius  its corners' radius
 * @param[in] colour  its colour
 */
static void fill(lv_layer_t *layer, const lv_area_t *a, int radius, lv_color_t colour)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = radius;
    d.bg_color = colour;
    lv_draw_rect(layer, &d, a);
}

/**
 * @brief A short line, round at both ends.
 * @param[in] layer  where
 * @param[in] x1  its start
 * @param[in] y1  ...
 * @param[in] x2  its end
 * @param[in] y2  ...
 * @param[in] width  its thickness, px
 * @param[in] colour  its colour
 */
static void stroke(lv_layer_t *layer, float x1, float y1, float x2, float y2, int width, lv_color_t colour)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1;
    d.p1.y = y1;
    d.p2.x = x2;
    d.p2.y = y2;
    d.width = width;
    d.color = colour;
    d.round_start = 1;
    d.round_end = 1;
    lv_draw_line(layer, &d);
}

/**
 * @brief Draws the head's face, looking the way it goes: two eyes; or, once the snake has filled the grid (its
 *        end), two crosses for eyes and a wavy mouth in front of them.
 * @param[in] layer  where
 * @param[in] a  the head's cell (inset)
 * @param[in] dir  0 east, 1 south, 2 west, 3 north
 * @param[in] dead  the snake's end: crosses and a ~ mouth
 */
static void draw_face(lv_layer_t *layer, const lv_area_t *a, int dir, bool dead)
{
    static const int FX[4] = {1, 0, -1, 0}, FY[4] = {0, 1, 0, -1};
    const int cx = (a->x1 + a->x2) / 2, cy = (a->y1 + a->y2) / 2;
    const int fx = FX[dir], fy = FY[dir], sx = -fy, sy = fx;   /* ahead, and across */
    const lv_color_t ink = lv_color_hex(0x10181C);
    for (int side = -1; side <= 1; side += 2) {
        if (dead) {                             /* an x */
            const int ex = cx - fx * 3 + sx * side * 8, ey = cy - fy * 3 + sy * side * 8;
            stroke(layer, ex - 4, ey - 4, ex + 4, ey + 4, 3, ink);
            stroke(layer, ex - 4, ey + 4, ex + 4, ey - 4, 3, ink);
            continue;
        }
        const int ex = cx + fx * 6 + sx * side * 8, ey = cy + fy * 6 + sy * side * 8;
        const lv_area_t white = {ex - 5, ey - 5, ex + 5, ey + 5};
        fill(layer, &white, LV_RADIUS_CIRCLE, lv_color_white());
        const int px = ex + fx * 2, py = ey + fy * 2;
        const lv_area_t pupil = {px - 2, py - 2, px + 2, py + 2};
        fill(layer, &pupil, LV_RADIUS_CIRCLE, ink);
    }
    if (dead) {                                 /* a ~ across the front of the head */
        const float mx = cx + fx * 10.0f, my = cy + fy * 10.0f;
        float px = 0, py = 0;
        for (int k = 0; k <= 8; k++) {
            const float u = -9.0f + 18.0f * k / 8, w = 2.5f * sinf(u * 0.35f);   /* (one wave: up, then down) */
            const float x = mx + sx * u + fx * w, y = my + sy * u + fy * w;
            if (k) {
                stroke(layer, px, py, x, y, 3, ink);
            }
            px = x;
            py = y;
        }
    }
}

/**
 * @brief Draws the grid and the snake: each segment a rounded square, joined to the next by a band; striped two
 *        segments at a time (each keeps its colour as the snake moves on), the head with eyes; gold when full.
 * @param[in] e  the event (LV_EVENT_DRAW_MAIN_END)
 */
static void sn_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    const bool full = sn_full_since != 0;
    for (int y = 0; y < SNAKE_N; y++) {
        for (int x = 0; x < SNAKE_N; x++) {
            lv_area_t a;
            if ((x + y) & 1) {
                cell_area(x, y, 0, &a);
                fill(layer, &a, 0, lv_color_hex(SN_BG2));
            }
            uint32_t id;
            int links;
            const int what = snake_at(x, y, &id, &links);
            if (!what) {
                continue;
            }
            const lv_color_t col = lv_color_hex(full                ? ((id >> 1) & 1 ? SV_GOLD : SV_YELLOW_E)
                                                : what == 2           ? SV_GREEN_A
                                                : ((id >> 1) & 1)     ? SV_GREEN
                                                : SV_GREEN_E);
            cell_area(x, y, SN_INSET, &a);
            fill(layer, &a, 12, col);
            lv_area_t c;
            cell_area(x, y, 0, &c);
            for (int d = 0; d < 4; d++) {       /* the band to each neighbour it goes on to (half of it: theirs) */
                if (!(links >> d & 1)) {
                    continue;
                }
                lv_area_t b = a;
                const int mx = (c.x1 + c.x2) / 2, my = (c.y1 + c.y2) / 2;
                if (d == 0) {
                    b.x1 = mx, b.x2 = c.x2;
                } else if (d == 2) {
                    b.x1 = c.x1, b.x2 = mx;
                } else if (d == 1) {
                    b.y1 = my, b.y2 = c.y2;
                } else {
                    b.y1 = c.y1, b.y2 = my;
                }
                fill(layer, &b, 0, col);
            }
            if (what == 2) {
                draw_face(layer, &a, snake_dir(), full);
            }
        }
    }
}

/**
 * @brief The first fruit emoji ("grapes": the fruit and vegetables, to the brown mushroom, follow it in the
 *        set), looked up once.
 * @return the avatar, -1 if it isn't there
 */
static int first_fruit(void)
{
    if (sn_first_fruit == -2) {
        sn_first_fruit = -1;
        for (int i = 0; i < AVATAR_WORD_COUNT; i++) {
            if (!strncmp(avatar_words(i), "grapes:", 7)) {
                sn_first_fruit = i;
                break;
            }
        }
    }
    return sn_first_fruit;
}

/**
 * @brief A step of the fruit's pop as it appears.
 * @param[in] var  the image
 * @param[in] v  its scale, 256 = full size
 */
static void fruit_pop_cb(void *var, int32_t v)
{
    lv_image_set_scale((lv_obj_t *)var, (uint32_t)v);
}

/**
 * @brief The fruit shown where the core put it: a new emoji, popping up.
 */
static void show_fruit(void)
{
    int fx, fy;
    const uint32_t kind = snake_fruit(&fx, &fy);
    if (fx < 0) {
        lv_obj_add_flag(sn_fruit, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(sn_fruit, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(sn_fruit, fx * SN_CELL + (SN_CELL - SN_FRUIT_PX) / 2, fy * SN_CELL + (SN_CELL - SN_FRUIT_PX) / 2);
    const int first = first_fruit();
    const uint32_t full = 256 * SN_FRUIT_PX / AVATAR_SIZE;
    if (first >= 0 && is_avatars_ready()) {
        lv_image_set_src(sn_fruit, avatar_image(first + (int)(kind % SN_FRUITS)));
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, sn_fruit);
    lv_anim_set_exec_cb(&a, fruit_pop_cb);
    lv_anim_set_values(&a, 0, (int32_t)full);
    lv_anim_set_duration(&a, 260);
    lv_anim_set_path_cb(&a, lv_anim_path_overshoot);
    lv_anim_start(&a);
}

/**
 * @brief The steps (as often as the snake's length says), and when it's full, a new snake after a while.
 * @param[in] t  the timer
 */
static void sn_tick(lv_timer_t *t)
{
    if (sn_full_since) {
        if (lv_tick_elaps(sn_full_since) < SN_FULL_MS) {
            return;
        }
        sn_full_since = 0;
        snake_start(esp_random());
        show_fruit();
        lv_obj_invalidate(sn_area);
        lv_timer_set_period(t, SN_SLOW_MS);
        return;
    }
    const int ev = snake_step();
    int xs[6], ys[6];
    const int n = snake_dirty(xs, ys);
    for (int i = 0; i < n; i++) {               /* only the cells it changed */
        lv_area_t a;
        cell_area(xs[i], ys[i], 0, &a);
        lv_obj_invalidate_area(sn_area, &a);
    }
    if (ev & SNAKE_ATE) {
        show_fruit();
    }
    if (ev & SNAKE_FULL || !ev) {
        sn_full_since = lv_tick_get() | 1;
        lv_obj_invalidate(sn_area);             /* (all gold) */
        return;
    }
    lv_timer_set_period(t, (uint32_t)(SN_SLOW_MS - (SN_SLOW_MS - SN_FAST_MS) * snake_len() / SNAKE_CELLS));
}

/* (documented in ui_sudoku.h) */
void saver_snake_shortcut(bool on)
{
    sn_shortcut = on;
}

/* (documented in ui_internal.h) */
bool saver_snake_start(lv_obj_t *parent)
{
    if (!snake_start(esp_random())) {
        return false;
    }
    while (sn_shortcut && snake_len() < SNAKE_CELLS - SN_SHORTCUT_LEFT) {   /* (devctl: near the end, at once) */
        snake_step();
    }
    sn_shortcut = false;
    sn_full_since = 0;
    sn_area = lv_obj_create(parent);
    lv_obj_remove_style_all(sn_area);
    lv_obj_set_size(sn_area, SNAKE_N * SN_CELL, SNAKE_N * SN_CELL);
    lv_obj_center(sn_area);
    lv_obj_set_style_bg_opa(sn_area, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sn_area, lv_color_hex(SN_BG), 0);
    lv_obj_remove_flag(sn_area, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(sn_area, sn_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
    sn_fruit = lv_image_create(sn_area);        /* (without the emoji: a red dot) */
    lv_obj_set_size(sn_fruit, SN_FRUIT_PX, SN_FRUIT_PX);
    lv_image_set_inner_align(sn_fruit, LV_IMAGE_ALIGN_CENTER);
    if (first_fruit() < 0 || !is_avatars_ready()) {
        lv_obj_set_style_radius(sn_fruit, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(sn_fruit, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(sn_fruit, lv_color_hex(SV_RED), 0);
    }
    show_fruit();
    sn_timer = lv_timer_create(sn_tick, SN_SLOW_MS, NULL);
    return true;
}

/* (documented in ui_internal.h) */
void saver_snake_stop(void)
{
    if (sn_timer) {
        lv_timer_delete(sn_timer);
        sn_timer = NULL;
    }
    if (sn_fruit) {
        lv_anim_delete(sn_fruit, NULL);
    }
    sn_area = NULL;                             /* (its objects go with the cover's: saver_show_stop()) */
    sn_fruit = NULL;
    snake_free();
}
