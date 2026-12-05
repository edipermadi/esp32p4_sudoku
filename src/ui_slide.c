/**
 * @file ui_slide.c
 * @ingroup ui_slide
 * @brief The Sliding tiles screen: the frame and its tiles (sliding in a short animation), the size tabs,
 *        the moves and the clock.
 */
#include "ui_slide.h"
#include "ui_internal.h"
#include "slide_core.h"
#include "esp_random.h"
#include "esp_timer.h"

/* this file's own functions, in any order */
static void sl_tile_cb(lv_event_t *e);
static void sl_new_tap_cb(lv_event_t *e);
static void sl_level_cb(lv_event_t *e);
static void sl_poll(lv_timer_t *t);
static void sl_refresh(void);
static void build_frame(void);

#define FRAME_Y  174                    /**< the frame's top */
#define FRAME_S  528                    /**< its side */
#define GAP      8                      /**< between tiles */
#define SLIDE_MS 110                    /**< a tile sliding */
#define POLL_MS  200                    /**< the clock */

/** the size tabs */
static const char *const LEVEL_MAP[] = {"3 x 3", "4 x 4", "5 x 5", ""};

/* the puzzle: kept across a theme change's rebuild and while the screen is left, not at power off */
static slide_t s_g;                     /**< the puzzle */
static bool s_started;                  /**< s_g is set up */
static int s_level = SLIDE_4;           /**< the size: a slide_level_t */
static uint32_t s_ms;                   /**< the clock: time spent since the first slide, ms (only while shown) */
static int64_t s_tick_us;               /**< the clock's last reading */
static bool s_was_solved;               /**< solved when last drawn (the sound once) */

/* the screen */
static lv_obj_t *s_scr;                 /**< the screen */
static lv_obj_t *s_frame;               /**< the frame */
static lv_obj_t *s_tile[SLIDE_CELLS];   /**< the tiles, by number (0 unused) */
static int s_pitch;                     /**< a cell's pitch, px */
static lv_obj_t *s_time;                /**< the clock */
static lv_obj_t *s_moves;               /**< the moves */
static lv_obj_t *s_status;              /**< "Tap a tile next to the space", "Solved!" ... */
static lv_obj_t *s_tabs;                /**< the size tabs */
static lv_timer_t *s_timer;             /**< sl_poll(), while the page is shown */

/**
 * @brief A new shuffle at s_level, the clock at 0.
 */
static void new_game(void)
{
    slide_init(&s_g, (slide_level_t)s_level, esp_random());
    s_started = true;
    s_ms = 0;
    s_was_solved = false;
}

/**
 * @brief A tile's x or y in the frame for a column or row.
 * @param[in] i  the column (or row)
 * @return px
 */
static int cell_pos(int i)
{
    return GAP + i * s_pitch;
}

/**
 * @brief The time as text.
 * @param[out] buf  gets "1:23"
 * @param[in] n  its size
 */
static void time_text(char *buf, size_t n)
{
    const unsigned s = s_ms / 1000;
    snprintf(buf, n, "%u:%02u", s / 60, s % 60);
}

/**
 * @brief Draws the clock, the moves and the status line.
 */
static void sl_status(void)
{
    if (!s_frame) {
        return;
    }
    char t[16], text[64];
    time_text(t, sizeof(t));
    lv_label_set_text(s_time, t);
    lv_label_set_text_fmt(s_moves, "%u moves", (unsigned)s_g.moves);
    if (is_slide_solved(&s_g)) {
        snprintf(text, sizeof(text), "Solved in %s!", t);
    } else {
        snprintf(text, sizeof(text), "%d of %d in place", slide_in_place(&s_g), s_g.n * s_g.n - 1);
    }
    lv_label_set_text(s_status, text);
}

/**
 * @brief Colours each tile by whether it's in its place; the status; the sound when it has just been solved.
 */
static void sl_refresh(void)
{
    if (!s_frame) {
        return;
    }
    for (int c = 0; c < s_g.n * s_g.n; c++) {
        const int v = s_g.tile[c];
        if (v) {
            const bool home = v == c + 1;
            lv_obj_set_style_bg_color(s_tile[v], home ? C_ACCENT : C_CARD2, 0);
            lv_obj_set_style_text_color(lv_obj_get_child(s_tile[v], 0), home ? lv_color_white() : C_TEXT, 0);
        }
    }
    sl_status();
    const bool solved = is_slide_solved(&s_g);
    if (solved && !s_was_solved) {
        sfx_play(SFX_SOLVED);
    }
    s_was_solved = solved;
}

/**
 * @brief A sliding tile's x.
 * @param[in] obj  the tile
 * @param[in] v  its x
 */
static void anim_x_cb(void *obj, int32_t v)
{
    lv_obj_set_x((lv_obj_t *)obj, v);
}

/**
 * @brief A sliding tile's y.
 * @param[in] obj  the tile
 * @param[in] v  its y
 */
static void anim_y_cb(void *obj, int32_t v)
{
    lv_obj_set_y((lv_obj_t *)obj, v);
}

/**
 * @brief Slides a tile from where it's drawn to its cell.
 * @param[in] v  the tile's number
 * @param[in] cell  its cell now
 */
static void slide_to(int v, int cell)
{
    lv_obj_t *o = s_tile[v];
    const int x = cell_pos(cell % s_g.n), y = cell_pos(cell / s_g.n);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_duration(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    if (lv_obj_get_x(o) != x) {
        lv_anim_delete(o, anim_x_cb);
        lv_anim_set_exec_cb(&a, anim_x_cb);
        lv_anim_set_values(&a, lv_obj_get_x(o), x);
        lv_anim_start(&a);
    }
    if (lv_obj_get_y(o) != y) {
        lv_anim_delete(o, anim_y_cb);
        lv_anim_set_exec_cb(&a, anim_y_cb);
        lv_anim_set_values(&a, lv_obj_get_y(o), y);
        lv_anim_start(&a);
    }
}

/**
 * @brief A tile tapped: it and those between it and the space slide toward the space.
 * @param[in] e  the event (user data: the tile's number)
 */
static void sl_tile_cb(lv_event_t *e)
{
    const int v = (int)(intptr_t)lv_event_get_user_data(e);
    int cell = -1;
    for (int c = 0; c < s_g.n * s_g.n; c++) {
        cell = s_g.tile[c] == v ? c : cell;
    }
    if (cell < 0 || slide_tap(&s_g, cell) == 0) {
        return;
    }
    for (int c = 0; c < s_g.n * s_g.n; c++) {
        if (s_g.tile[c]) {
            slide_to(s_g.tile[c], c);
        }
    }
    sfx_play(SFX_TOUCH);
    sl_refresh();
}

/**
 * @brief New game: a new shuffle of the same size.
 * @param[in] e  the event
 */
static void sl_new_tap_cb(lv_event_t *e)
{
    new_game();
    build_frame();
    sl_refresh();
}

/**
 * @brief A size tab: a new shuffle of that size.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void sl_level_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > SLIDE_5 || (int)sel == s_level) {
        return;
    }
    s_level = (int)sel;
    new_game();
    build_frame();
    sl_refresh();
}

/**
 * @brief The clock: counting from the first slide until solved, while the page is shown.
 * @param[in] t  the timer
 */
static void sl_poll(lv_timer_t *t)
{
    const int64_t now = esp_timer_get_time();
    if (s_g.moves > 0 && !is_slide_solved(&s_g)) {
        s_ms += (uint32_t)((now - s_tick_us) / 1000);
    }
    s_tick_us = now;
    sl_status();
}

/**
 * @brief (Re)builds the frame and its tiles for s_g.
 */
static void build_frame(void)
{
    if (s_frame) {
        lv_obj_delete(s_frame);
    }
    const int n = s_g.n;
    s_pitch = (FRAME_S - GAP) / n;
    const int side = n * s_pitch + GAP;
    s_frame = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_frame);
    lv_obj_set_size(s_frame, side, side);
    lv_obj_set_pos(s_frame, (SCR_W - side) / 2, FRAME_Y);
    lv_obj_set_style_radius(s_frame, 16, 0);
    lv_obj_set_style_bg_opa(s_frame, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_frame, C_CARD, 0);
    lv_obj_set_scrollable(s_frame, false);
    const lv_font_t *font = n == 3 ? &font_digits_96 : n == 4 ? &font_digits_52 : &font_digits_44;
    memset(s_tile, 0, sizeof(s_tile));
    for (int c = 0; c < n * n; c++) {
        const int v = s_g.tile[c];
        if (!v) {
            continue;
        }
        lv_obj_t *o = lv_obj_create(s_frame);
        s_tile[v] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, s_pitch - GAP, s_pitch - GAP);
        lv_obj_set_pos(o, cell_pos(c % n), cell_pos(c / n));
        lv_obj_set_style_radius(o, 12, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_scrollable(o, false);
        lv_obj_set_clickable(o, true);
        lv_obj_add_event_cb(o, sl_tile_cb, LV_EVENT_PRESSED, (void *)(intptr_t)v);   /* (on the press: quick) */
        lv_obj_t *l = make_label(o, font, C_TEXT);
        lv_label_set_text_fmt(l, "%d", v);
        lv_obj_center(l);
    }
}

/* (documented in ui_slide.h) */
void slide_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    s_scr = scr;
    s_frame = NULL;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Sliding tiles");
    lv_obj_set_pos(t, 150, 20);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, sl_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, LEVEL_MAP, s_level);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, sl_level_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the clock, the moves, the status: centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 24, 0);
    s_time = make_label(row, &lv_font_montserrat_22, C_MUTED);
    lv_obj_set_style_min_width(s_time, 80, 0);
    s_moves = make_label(row, &lv_font_montserrat_20, C_MUTED);
    s_status = make_label(row, &lv_font_montserrat_20, C_TEXT);

    build_frame();
    s_was_solved = is_slide_solved(&s_g);
    s_timer = lv_timer_create(sl_poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    sl_refresh();
}

/* (documented in ui_slide.h) */
void slide_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        s_tick_us = esp_timer_get_time();
        sl_refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_slide.h) */
bool is_slide_in_progress(void)
{
    return s_started && s_g.moves > 0 && !is_slide_solved(&s_g);
}

/* (documented in ui_slide.h) */
void slide_ui_dump(games_dump_fn out)
{
    out("MINI slide size=%d moves=%u inplace=%d solved=%d time=%u\n", s_g.n, (unsigned)s_g.moves, slide_in_place(&s_g),
        is_slide_solved(&s_g), (unsigned)(s_ms / 1000));
    for (int row = 0; row < s_g.n; row++) {
        char line[SLIDE_MAX * 3 + 1];
        int k = 0;
        for (int c = 0; c < s_g.n; c++) {
            k += snprintf(line + k, sizeof(line) - (size_t)k, c ? " %d" : "%d", s_g.tile[row * s_g.n + c]);
        }
        out("ROW %s\n", line);
    }
    lv_area_t a;                                    /* the cells: the top left one's centre, the pitch */
    lv_obj_get_coords(s_frame, &a);
    out("TAP %d %d %d %d\n", a.x1 + GAP + (s_pitch - GAP) / 2, a.y1 + GAP + (s_pitch - GAP) / 2, s_pitch, s_pitch);
}
