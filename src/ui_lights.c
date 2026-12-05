/**
 * @file ui_lights.c
 * @ingroup ui_lights
 * @brief The Lights Out screen: the grid of lights, the size tabs, the hint, restart and new game, the presses
 *        and the clock.
 */
#include "ui_lights.h"
#include "ui_internal.h"
#include "lights_core.h"
#include "esp_random.h"
#include "esp_timer.h"

/* this file's own functions, in any order */
static void lo_cell_cb(lv_event_t *e);
static void lo_hint_cb(lv_event_t *e);
static void lo_restart_cb(lv_event_t *e);
static void lo_new_tap_cb(lv_event_t *e);
static void lo_level_cb(lv_event_t *e);
static void lo_poll(lv_timer_t *t);
static void lo_refresh(void);
static void build_grid(void);

#define GRID_Y   174                    /**< the grid's top */
#define GRID_S   528                    /**< its side */
#define GAP      8                      /**< between cells */
#define POLL_MS  200                    /**< the clock */
#define C_LIT    lv_color_hex(0xF5C518) /**< a light on */

/** the size tabs */
static const char *const LEVEL_MAP[] = {"3 x 3", "4 x 4", "5 x 5", "6 x 6", "7 x 7", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static lights_t s_g;                    /**< the game */
static bool s_started;                  /**< s_g is set up */
static int s_level = LIGHTS_5;          /**< the size: a lights_level_t */
static uint32_t s_ms;                   /**< the clock: time spent since the first press, ms (only while shown) */
static int64_t s_tick_us;               /**< the clock's last reading */
static bool s_was_solved;               /**< cleared when last drawn (the sound once) */
static int s_hint = -1;                 /**< the cell the lightbulb ringed, -1: none */

/* the screen */
static lv_obj_t *s_scr;                 /**< the screen */
static lv_obj_t *s_grid;                /**< the grid */
static lv_obj_t *s_cell[LIGHTS_CELLS];  /**< the cells */
static lv_obj_t *s_time;                /**< the clock */
static lv_obj_t *s_presses;             /**< the presses */
static lv_obj_t *s_status;              /**< "7 lights on", "Cleared!" ... */
static lv_obj_t *s_tabs;                /**< the size tabs */
static lv_timer_t *s_timer;             /**< lo_poll(), while the page is shown */

/**
 * @brief The clock at 0, no hint (a new deal, or the same one again).
 */
static void fresh_start(void)
{
    s_ms = 0;
    s_was_solved = false;
    s_hint = -1;
}

/**
 * @brief A new deal at s_level.
 */
static void new_game(void)
{
    lights_init(&s_g, (lights_level_t)s_level, esp_random());
    s_started = true;
    fresh_start();
}

/**
 * @brief Draws the clock, the presses and the status line.
 */
static void lo_status(void)
{
    if (!s_grid) {
        return;
    }
    char t[16];
    const unsigned s = s_ms / 1000;
    snprintf(t, sizeof(t), "%u:%02u", s / 60, s % 60);
    lv_label_set_text(s_time, t);
    lv_label_set_text_fmt(s_presses, "%u presses (fewest %u)", (unsigned)s_g.presses, (unsigned)s_g.best);
    if (is_lights_solved(&s_g)) {
        lv_label_set_text_fmt(s_status, s_g.presses <= s_g.best ? "Cleared in %s, perfect!" : "Cleared in %s!", t);
    } else {
        const int lit = lights_lit(&s_g);
        lv_label_set_text_fmt(s_status, lit == 1 ? "%d light on" : "%d lights on", lit);
    }
}

/**
 * @brief Draws each cell (on or off, the hint's ring); the status; the sound when it has just been cleared.
 */
static void lo_refresh(void)
{
    if (!s_grid) {
        return;
    }
    for (int c = 0; c < s_g.n * s_g.n; c++) {
        const bool on = (s_g.on >> c) & 1;
        lv_obj_t *o = s_cell[c];
        lv_obj_set_style_bg_color(o, on ? C_LIT : C_CARD2, 0);
        lv_obj_set_style_shadow_width(o, on ? 24 : 0, 0);
        lv_obj_set_style_border_width(o, c == s_hint ? 5 : 0, 0);
    }
    lo_status();
    const bool solved = is_lights_solved(&s_g);
    if (solved && !s_was_solved) {
        sfx_play(SFX_SOLVED);
    }
    s_was_solved = solved;
}

/**
 * @brief A cell pressed: it and its neighbours switched.
 * @param[in] e  the event (user data: the cell)
 */
static void lo_cell_cb(lv_event_t *e)
{
    const int c = (int)(intptr_t)lv_event_get_user_data(e);
    if (!lights_press(&s_g, c)) {
        return;
    }
    if (s_g.presses == 1) {
        s_tick_us = esp_timer_get_time();       /* (the clock from the first press) */
    }
    s_hint = -1;
    sfx_play(SFX_TOUCH);
    lo_refresh();
}

/**
 * @brief The lightbulb: rings a cell of the fewest presses that clear the grid from here (the one nearest the
 *        top left).
 * @param[in] e  the event
 */
static void lo_hint_cb(lv_event_t *e)
{
    uint64_t p;
    if (is_lights_solved(&s_g) || !lights_solve(s_g.on, s_g.n, &p) || !p) {
        return;
    }
    s_hint = __builtin_ctzll(p);
    lo_refresh();
}

/**
 * @brief ↺: the same deal again.
 * @param[in] e  the event
 */
static void lo_restart_cb(lv_event_t *e)
{
    lights_restart(&s_g);
    fresh_start();
    lo_refresh();
}

/**
 * @brief ⟳: a new deal of the same size.
 * @param[in] e  the event
 */
static void lo_new_tap_cb(lv_event_t *e)
{
    new_game();
    build_grid();
    lo_refresh();
}

/**
 * @brief A size tab: a new deal of that size.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void lo_level_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > LIGHTS_7 || (int)sel == s_level) {
        return;
    }
    s_level = (int)sel;
    new_game();
    build_grid();
    lo_refresh();
}

/**
 * @brief The clock: counting from the first press until cleared, while the page is shown.
 * @param[in] t  the timer
 */
static void lo_poll(lv_timer_t *t)
{
    const int64_t now = esp_timer_get_time();
    if (s_g.presses > 0 && !is_lights_solved(&s_g)) {
        s_ms += (uint32_t)((now - s_tick_us) / 1000);
    }
    s_tick_us = now;
    lo_status();
}

/**
 * @brief (Re)builds the grid and its cells for s_g.
 */
static void build_grid(void)
{
    if (s_grid) {
        lv_obj_delete(s_grid);
    }
    const int n = s_g.n;
    const int pitch = (GRID_S - GAP) / n;
    const int side = n * pitch + GAP;
    s_grid = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_grid);
    lv_obj_set_size(s_grid, side, side);
    lv_obj_set_pos(s_grid, (SCR_W - side) / 2, GRID_Y);
    lv_obj_set_style_radius(s_grid, 16, 0);
    lv_obj_set_style_bg_opa(s_grid, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_grid, C_CARD, 0);
    lv_obj_set_scrollable(s_grid, false);
    memset(s_cell, 0, sizeof(s_cell));
    for (int c = 0; c < n * n; c++) {
        lv_obj_t *o = lv_obj_create(s_grid);
        s_cell[c] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, pitch - GAP, pitch - GAP);
        lv_obj_set_pos(o, GAP + (c % n) * pitch, GAP + (c / n) * pitch);
        lv_obj_set_style_radius(o, 12, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_color(o, C_LIT, 0);
        lv_obj_set_style_shadow_opa(o, LV_OPA_50, 0);
        lv_obj_set_style_border_color(o, C_ACCENT, 0);        /* (the hint: a ring, seen on a light on or off) */
        lv_obj_set_scrollable(o, false);
        lv_obj_set_clickable(o, true);
        lv_obj_add_event_cb(o, lo_cell_cb, LV_EVENT_PRESSED, (void *)(intptr_t)c);   /* (on the press: quick) */
    }
}

/* (documented in ui_lights.h) */
void lights_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    s_scr = scr;
    s_grid = NULL;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Lights Out");
    lv_obj_set_pos(t, 150, 20);
    make_btn(scr, 476, 10, 72, 52, SYMBOL_BULB, &font_icons_24, lo_hint_cb, NULL);
    make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, lo_restart_cb, NULL);         /* the same deal */
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, lo_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, LEVEL_MAP, s_level);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, lo_level_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the clock, the presses, the status: centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 24, 0);
    s_time = make_label(row, &lv_font_montserrat_22, C_MUTED);
    lv_obj_set_style_min_width(s_time, 80, 0);
    s_presses = make_label(row, &lv_font_montserrat_20, C_MUTED);
    s_status = make_label(row, &lv_font_montserrat_20, C_TEXT);

    build_grid();
    s_was_solved = is_lights_solved(&s_g);
    s_timer = lv_timer_create(lo_poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    lo_refresh();
}

/* (documented in ui_lights.h) */
void lights_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        s_tick_us = esp_timer_get_time();
        lo_refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_lights.h) */
bool is_lights_in_progress(void)
{
    return s_started && s_g.presses > 0 && !is_lights_solved(&s_g);
}

/* (documented in ui_lights.h) */
void lights_ui_dump(games_dump_fn out)
{
    out("MINI lights size=%d presses=%u fewest=%d lit=%d solved=%d hint=%d time=%u\n", s_g.n, (unsigned)s_g.presses,
        s_g.best, lights_lit(&s_g), is_lights_solved(&s_g), s_hint, (unsigned)(s_ms / 1000));
    for (int row = 0; row < s_g.n; row++) {
        char line[LIGHTS_MAX + 1];
        for (int c = 0; c < s_g.n; c++) {
            line[c] = (s_g.on >> (row * s_g.n + c)) & 1 ? '1' : '0';
        }
        line[s_g.n] = 0;
        out("ROW %s\n", line);
    }
    games_dump_tap(out, s_cell[0], s_cell[1], s_cell[s_g.n]);
}
