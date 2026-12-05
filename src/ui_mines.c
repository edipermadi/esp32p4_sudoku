/**
 * @file ui_mines.c
 * @ingroup ui_mines
 * @brief The Mines screen: the grid, flags, the hint, the size tabs and the clock; the first tap's deal made
 *        in a task on core 0.
 */
#include "ui_mines.h"
#include "ui_internal.h"
#include "mines_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void mn_cell_cb(lv_event_t *e);
static void mn_hint_cb(lv_event_t *e);
static void mn_flag_mode_cb(lv_event_t *e);
static void mn_new_tap_cb(lv_event_t *e);
static void mn_level_cb(lv_event_t *e);
static void mn_poll(lv_timer_t *t);
static void mn_refresh(void);
static void build_grid(void);

#define GRID_Y   166                    /**< the grid's top */
#define GAP      3                      /**< between cells */
#define POLL_MS  100                    /**< the clock and the deal looked at */

/** the size tabs */
static const char *const LEVEL_MAP[] = {"Easy", "Medium", "Hard", ""};
/** a cell's pitch at each level, px (Easy 10 x 8, Medium 13 x 10, Hard 16 x 12) */
static const uint8_t PITCH[3] = {66, 52, 43};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static mines_t s_g;                     /**< the game */
static bool s_started;                  /**< s_g is set up */
static int s_level;                     /**< the size: a mines_level_t */
static uint32_t s_ms;                   /**< the clock: time played, ms (only while shown) */
static int64_t s_tick_us;               /**< the clock's last reading */
static bool s_flag_mode;                /**< a tap flags (and a long press opens) */
static int s_hint = -1;                 /**< the cell the lightbulb showed, -1: none */
static int s_shown_state = -1;          /**< the state last drawn (a sound when it ends) */

/* the deal: the first tap's mines_open() runs in deal_task */
static volatile bool s_dealing;         /**< deal_task is running: taps wait */
static int s_deal_cell;                 /**< the cell tapped */

/* the screen */
static lv_obj_t *s_scr;                 /**< the screen */
static lv_obj_t *s_grid;                /**< the grid */
static lv_obj_t *s_cell[MINES_MAX];     /**< its cells */
static lv_obj_t *s_mark[MINES_MAX];     /**< their labels: a number, a flag, a mine */
static lv_obj_t *s_left;                /**< mines left to flag */
static lv_obj_t *s_time;                /**< the clock */
static lv_obj_t *s_status;              /**< "Tap a cell to start", "Cleared!" ... */
static lv_obj_t *s_flag_btn;            /**< the flag mode button */
static lv_obj_t *s_tabs;                /**< the size tabs */
static lv_timer_t *s_timer;             /**< mn_poll(), while the page is shown */

/**
 * @brief A number's colour.
 * @param[in] n  1..8
 * @return the colour
 */
static lv_color_t num_color(int n)
{
    switch (n) {
    case 1:
        return C_ACCENT;
    case 2:
        return C_GREEN;
    case 3:
        return C_RED;
    case 4:
        return lv_color_hex(0x8E6BD8);
    case 5:
        return C_ORANGE;
    case 6:
        return lv_color_hex(0x1FA2A0);
    case 7:
        return C_TEXT;
    default:
        return C_MUTED;
    }
}

/**
 * @brief The first tap's deal (core 0): s_g's mines placed and checked, the cell opened.
 * @param[in] arg  unused
 */
static void deal_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    mines_open(&s_g, s_deal_cell);
    printf("mines: %s grid dealt in %u tries, %d ms, stack left %u\n", LEVEL_MAP[s_g.level], (unsigned)s_g.tries,
           (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_dealing = false;
    vTaskDelete(NULL);
}

/**
 * @brief A new grid at s_level, nothing dealt, the clock at 0.
 */
static void new_game(void)
{
    mines_init(&s_g, (mines_level_t)s_level, esp_random());
    s_started = true;
    s_ms = 0;
    s_hint = -1;
    s_shown_state = MINES_READY;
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
 * @brief Draws one cell from the game.
 * @param[in] c  the cell
 */
static void draw_cell(int c)
{
    const int v = mines_view(&s_g, c);
    lv_obj_t *o = s_cell[c], *l = s_mark[c];
    const bool hidden = v == MINES_HIDDEN || v == MINES_FLAG;
    lv_obj_set_style_bg_color(o, v == MINES_BOOM ? C_RED : hidden ? C_ACCENT : C_CARD, 0);
    lv_obj_set_style_border_width(o, c == s_hint && v == MINES_HIDDEN ? 4 : 0, 0);
    lv_color_t col = lv_color_white();
    const char *text = "";
    char num[2] = "";
    if (v >= 1 && v <= 8) {
        num[0] = (char)('0' + v);
        text = num;
        col = num_color(v);
    } else if (v == MINES_FLAG) {
        text = SYMBOL_FLAG;
    } else if (v == MINES_MINE) {
        text = SYMBOL_BOMB;
        col = C_TEXT;
    } else if (v == MINES_BOOM) {
        text = SYMBOL_BOMB;
    } else if (v == MINES_WRONG) {
        text = LV_SYMBOL_CLOSE;
        col = C_RED;
    }
    lv_label_set_text(l, text);
    lv_obj_set_style_text_color(l, col, 0);
}

/**
 * @brief Draws the grid, the counts, the clock and the status line; a sound when the game has just ended.
 */
static void mn_refresh(void)
{
    if (!s_grid) {
        return;
    }
    const int n = s_g.cols * s_g.rows;
    for (int c = 0; c < n && !s_dealing; c++) {     /* (the deal task writes the grid meanwhile) */
        draw_cell(c);
    }
    lv_label_set_text_fmt(s_left, SYMBOL_BOMB " %d", mines_left(&s_g));
    char t[16], text[64];
    time_text(t, sizeof(t));
    lv_label_set_text(s_time, t);
    switch (s_g.state) {
    case MINES_READY:
        snprintf(text, sizeof(text), "%s", s_dealing ? "Dealing ..." : "Tap any cell to start");
        break;
    case MINES_WON:
        snprintf(text, sizeof(text), "Cleared in %s!", t);
        break;
    case MINES_LOST:
        snprintf(text, sizeof(text), "Boom! %s for a new grid", LV_SYMBOL_REFRESH);
        break;
    default:
        snprintf(text, sizeof(text), "%s", s_flag_mode ? "Tap: flag  -  hold: open" : "Tap: open  -  hold: flag");
        break;
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_state(s_flag_btn, LV_STATE_CHECKED, s_flag_mode);
    if (s_shown_state != s_g.state) {
        if (s_g.state == MINES_WON) {
            sfx_play(SFX_SOLVED);
        } else if (s_g.state == MINES_LOST) {
            sfx_play(SFX_ERROR);
        }
        s_shown_state = s_g.state;
    }
}

/**
 * @brief Opens a cell, or flags it (a tap or a long press, by the flag mode).
 * @param[in] c  the cell
 * @param[in] flag  flag it (else open it)
 */
static void act(int c, bool flag)
{
    if (s_dealing || s_g.state > MINES_PLAYING) {
        return;
    }
    s_hint = -1;
    if (flag) {
        if (mines_flag(&s_g, c)) {
            sfx_play(SFX_TOUCH);
        }
    } else if (s_g.state == MINES_READY) {
        s_deal_cell = c;
        s_dealing = true;
        if (xTaskCreatePinnedToCore(deal_task, "mines", 4096, NULL, 2, NULL, 0) != pdPASS) {
            s_dealing = false;
            mines_open(&s_g, c);            /* (no task: dealt here, a moment's pause) */
        }
    } else {
        mines_open(&s_g, c);
    }
    mn_refresh();
}

/**
 * @brief A cell tapped or held.
 * @param[in] e  the event (user data: the cell)
 */
static void mn_cell_cb(lv_event_t *e)
{
    const int c = (int)(intptr_t)lv_event_get_user_data(e);
    const bool held = lv_event_get_code(e) == LV_EVENT_LONG_PRESSED;
    act(c, held != s_flag_mode);
}

/**
 * @brief The lightbulb: a cell the open numbers prove safe gets a ring.
 * @param[in] e  the event
 */
static void mn_hint_cb(lv_event_t *e)
{
    if (s_dealing) {
        return;
    }
    if (s_g.state == MINES_READY) {
        sudoku_ui_notice("Tap any cell: the first is always safe.", 2500);
        return;
    }
    s_hint = mines_hint(&s_g);
    if (s_hint < 0 && s_g.state == MINES_PLAYING) {
        sudoku_ui_notice("Nothing is certain from the open numbers alone: your flags may help.", 3000);
    }
    mn_refresh();
}

/**
 * @brief The flag button: taps flag (and a long press opens), or the other way round.
 * @param[in] e  the event
 */
static void mn_flag_mode_cb(lv_event_t *e)
{
    s_flag_mode = !s_flag_mode;
    mn_refresh();
}

/**
 * @brief New game: a new grid, the same size.
 * @param[in] e  the event
 */
static void mn_new_tap_cb(lv_event_t *e)
{
    if (s_dealing) {
        return;
    }
    new_game();
    mn_refresh();
}

/**
 * @brief A size tab: a new grid of that size.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void mn_level_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 2 || (int)sel == s_level) {
        return;
    }
    if (s_dealing) {                        /* (after the deal: the tab put back) */
        lv_buttonmatrix_set_button_ctrl(s_tabs, (uint32_t)s_level, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    s_level = (int)sel;
    new_game();
    build_grid();
    mn_refresh();
}

/**
 * @brief The clock (counting while a game goes on and the page is shown), and the grid redrawn (the deal
 *        shows up once its task is done).
 * @param[in] t  the timer
 */
static void mn_poll(lv_timer_t *t)
{
    const int64_t now = esp_timer_get_time();
    if (s_g.state == MINES_PLAYING) {
        s_ms += (uint32_t)((now - s_tick_us) / 1000);
    }
    s_tick_us = now;
    mn_refresh();
}

/**
 * @brief (Re)builds the grid's cells for s_g's size.
 */
static void build_grid(void)
{
    if (s_grid) {
        lv_obj_delete(s_grid);
    }
    const int p = PITCH[s_g.level], w = s_g.cols * p, h = s_g.rows * p;
    s_grid = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_grid);
    lv_obj_set_size(s_grid, w, h);
    lv_obj_set_pos(s_grid, (SCR_W - w) / 2, GRID_Y);
    lv_obj_set_scrollable(s_grid, false);
    memset(s_cell, 0, sizeof(s_cell));
    for (int c = 0; c < s_g.cols * s_g.rows; c++) {
        lv_obj_t *o = lv_obj_create(s_grid);
        s_cell[c] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, p - GAP, p - GAP);
        lv_obj_set_pos(o, (c % s_g.cols) * p, (c / s_g.cols) * p);
        lv_obj_set_style_radius(o, p / 8, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(o, C_ORANGE, 0);     /* (the hint: a ring) */
        lv_obj_set_scrollable(o, false);
        lv_obj_set_clickable(o, true);
        lv_obj_add_event_cb(o, mn_cell_cb, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)c);
        lv_obj_add_event_cb(o, mn_cell_cb, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)c);
        s_mark[c] = make_label(o, &font_icons_24, C_TEXT);
        lv_obj_center(s_mark[c]);
    }
}

/* (documented in ui_mines.h) */
void mines_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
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
    lv_label_set_text(t, "Mines");
    lv_obj_set_pos(t, 150, 20);
    make_btn(scr, 476, 10, 72, 52, SYMBOL_BULB, &font_icons_24, mn_hint_cb, NULL);
    s_flag_btn = make_btn(scr, 556, 10, 72, 52, SYMBOL_FLAG, &font_icons_24, mn_flag_mode_cb, NULL);
    lv_obj_set_style_bg_color(s_flag_btn, C_ACCENT, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(s_flag_btn, lv_color_white(), LV_STATE_CHECKED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, mn_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, LEVEL_MAP, s_level);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, mn_level_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* mines left, the clock, the status: centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 24, 0);
    s_left = make_label(row, &font_icons_24, C_TEXT);
    s_time = make_label(row, &lv_font_montserrat_22, C_MUTED);
    lv_obj_set_style_min_width(s_time, 80, 0);
    s_status = make_label(row, &lv_font_montserrat_20, C_TEXT);

    build_grid();
    s_timer = lv_timer_create(mn_poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    mn_refresh();
}

/* (documented in ui_mines.h) */
void mines_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        s_tick_us = esp_timer_get_time();
        mn_refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_mines.h) */
bool is_mines_in_progress(void)
{
    return s_started && s_g.state == MINES_PLAYING;
}

/* (documented in ui_mines.h) */
void mines_ui_dump(games_dump_fn out)
{
    static const char *const LEVEL[] = {"easy", "medium", "hard"};
    static const char *const STATE[] = {"ready", "playing", "won", "lost"};
    out("MINI mines level=%s state=%s cols=%d rows=%d mines=%d left=%d flagmode=%d hint=%d time=%u busy=%d\n",
        LEVEL[s_g.level], STATE[s_g.state], s_g.cols, s_g.rows, s_g.mines, mines_left(&s_g), s_flag_mode, s_hint,
        (unsigned)(s_ms / 1000), s_dealing);
    for (int row = 0; row < s_g.rows; row++) {
        char line[32];
        for (int c = 0; c < s_g.cols; c++) {
            const int v = mines_view(&s_g, row * s_g.cols + c);
            line[c] = v == MINES_HIDDEN ? '#' : v <= 8 ? (char)('0' + v) : v == MINES_FLAG ? 'F'
                      : v == MINES_MINE ? '*' : v == MINES_BOOM ? 'X' : '!';
        }
        line[s_g.cols] = 0;
        out("ROW %s\n", line);
    }
    games_dump_tap(out, s_cell[0], s_cell[1], s_cell[s_g.cols]);
}
