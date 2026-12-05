/**
 * @file ui_nono.c
 * @ingroup ui_nono
 * @brief The Nonogram screen: the clues and the grid, filling and crossing by tap or drag, the size tabs and
 *        the clock; each new picture made in a task on core 0.
 */
#include "ui_nono.h"
#include "ui_internal.h"
#include "nono_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void nn_grid_cb(lv_event_t *e);
static void nn_cross_mode_cb(lv_event_t *e);
static void nn_new_tap_cb(lv_event_t *e);
static void nn_level_cb(lv_event_t *e);
static void nn_poll(lv_timer_t *t);
static void nn_refresh(void);
static void nn_status(void);
static void build_board(void);

#define AREA_Y    166                   /**< the clues' and grid's room: top */
#define AREA_W    696                   /**< its width */
#define AREA_H    540                   /**< its height */
#define BLOCK_GAP 3                     /**< the extra gap after every fifth cell */
#define CELL_GAP  2                     /**< between cells */
#define DIGIT_W   10                    /**< a clue digit's width (lv_font_montserrat_16), px */
#define SEP_W     9                     /**< between a row clue's numbers */
#define POLL_MS   200                   /**< the clock and the picture being made looked at */

/** the size tabs */
static const char *const LEVEL_MAP[] = {"5 x 5", "8 x 8", "10 x 10", "12 x 12", "15 x 15", ""};

/* the puzzle: kept across a theme change's rebuild and while the screen is left, not at power off */
static nono_t s_g;                      /**< the puzzle */
static bool s_started;                  /**< s_g is set up */
static int s_level = NONO_10;           /**< the size of the next picture: a nono_level_t */
static uint32_t s_ms;                   /**< the clock: time spent, ms (only while shown) */
static int64_t s_tick_us;               /**< the clock's last reading */
static bool s_cross_mode;               /**< a tap crosses (else fills) */
static bool s_was_solved;               /**< solved when last drawn (the sound once) */
static bool s_solved;                   /**< solved, as nn_refresh() last found */

/* a new picture: made in make_task into s_job, picked up by nn_poll() */
static nono_t s_job;                    /**< the picture being made */
static int s_job_level;                 /**< its size */
static volatile bool s_making;          /**< make_task is running */
static volatile bool s_made;            /**< s_job is ready */

/* a tap or drag: the cells along one line from where it began, turned from one mark to another */
static int s_anchor = -1;               /**< the cell the press began on, -1: none */
static int s_axis = -1;                 /**< the line followed: -1 not yet, 0 the row, 1 the column */
static uint8_t s_from;                  /**< the mark changed ... */
static uint8_t s_to;                    /**< ... into this */

/* the screen */
static lv_obj_t *s_scr;                 /**< the screen */
static lv_obj_t *s_board;               /**< the clues and the grid */
static lv_obj_t *s_grid;                /**< the grid (takes the presses) */
static lv_obj_t *s_cell[NONO_CELLS];    /**< its cells */
static lv_obj_t *s_x[NONO_CELLS];       /**< their crosses */
static lv_obj_t *s_row_clue[NONO_MAX];  /**< the rows' clues */
static lv_obj_t *s_col_clue[NONO_MAX];  /**< the columns' */
static int s_pitch;                     /**< a cell's pitch, px */
static lv_obj_t *s_time;                /**< the clock */
static lv_obj_t *s_status;              /**< "Tap or drag to fill", "Solved in 1:23!" ... */
static lv_obj_t *s_cross_btn;           /**< the cross mode button */
static lv_obj_t *s_tabs;                /**< the size tabs */
static lv_timer_t *s_timer;             /**< nn_poll(), while the page is shown */

/**
 * @brief Makes s_job (core 0).
 * @param[in] arg  unused
 */
static void make_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    nono_init(&s_job, (nono_level_t)s_job_level, esp_random());
    printf("nonogram: %s picture in %u tries, %d ms, stack left %u\n", LEVEL_MAP[s_job_level], (unsigned)s_job.tries,
           (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_made = true;
    s_making = false;
    vTaskDelete(NULL);
}

/**
 * @brief Starts making a picture at s_level (the one shown stays until it's ready).
 */
static void new_game(void)
{
    if (s_making || s_made) {
        return;
    }
    s_job_level = s_level;
    s_making = true;
    s_anchor = -1;
    if (xTaskCreatePinnedToCore(make_task, "nonogram", 6144, NULL, 2, NULL, 0) != pdPASS) {
        s_making = false;
    }
}

/**
 * @brief A cell's left (or top) in the grid: the pitch, and a wider gap after every fifth.
 * @param[in] i  the column (or row)
 * @return px
 */
static int cell_pos(int i)
{
    return i * s_pitch + i / 5 * BLOCK_GAP;
}

/**
 * @brief The column (or row) under a point in the grid.
 * @param[in] v  px from the grid's left (or top)
 * @return 0..n-1, -1: outside
 */
static int cell_at(int v)
{
    for (int i = 0; i < s_g.n; i++) {
        if (v >= cell_pos(i) && v < cell_pos(i) + s_pitch) {
            return i;
        }
    }
    return -1;
}

/**
 * @brief Draws one cell from the puzzle.
 * @param[in] c  the cell
 */
static void draw_cell(int c)
{
    const int m = s_g.mark[c];
    lv_obj_set_style_bg_color(s_cell[c], m == NONO_FILL ? C_ACCENT : C_CARD, 0);
    lv_obj_set_style_bg_opa(s_cell[c], m == NONO_FILL || !s_solved ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_hidden(s_x[c], m != NONO_CROSS || s_solved);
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
 * @brief Draws the clock, the status line and the cross button.
 */
static void nn_status(void)
{
    if (!s_grid) {
        return;
    }
    char t[16], text[64];
    time_text(t, sizeof(t));
    lv_label_set_text(s_time, t);
    if (s_making) {
        snprintf(text, sizeof(text), "Making a picture ...");
    } else if (s_solved) {
        snprintf(text, sizeof(text), "Solved in %s!", t);
    } else {
        snprintf(text, sizeof(text), "%s", s_cross_mode ? "Tap or drag: cross" : "Tap or drag: fill");
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_state(s_cross_btn, LV_STATE_CHECKED, s_cross_mode);
}

/**
 * @brief Draws the cells, the clues (dimmed when their line matches) and the status; the sound when it has
 *        just been solved.
 */
static void nn_refresh(void)
{
    if (!s_grid) {
        return;
    }
    const int n = s_g.n;
    s_solved = is_nono_solved(&s_g);
    for (int c = 0; c < n * n; c++) {
        draw_cell(c);
    }
    for (int i = 0; i < n; i++) {
        lv_obj_set_style_text_opa(s_row_clue[i], is_nono_line_done(&s_g, false, i) ? LV_OPA_40 : LV_OPA_COVER, 0);
        lv_obj_set_style_text_opa(s_col_clue[i], is_nono_line_done(&s_g, true, i) ? LV_OPA_40 : LV_OPA_COVER, 0);
    }
    nn_status();
    if (s_solved && !s_was_solved) {
        sfx_play(SFX_SOLVED);
    }
    s_was_solved = s_solved;
}

/**
 * @brief Turns the cells from the press's first cell to one along its line (only those still marked as
 *        the first one was).
 * @param[in] to_cell  the cell reached (taken onto the line)
 */
static void paint_to(int to_cell)
{
    const int n = s_g.n;
    const int ar = s_anchor / n, ac = s_anchor % n;
    int r = to_cell / n, c = to_cell % n;
    if (s_axis < 0 && to_cell != s_anchor) {
        const int dr = r > ar ? r - ar : ar - r, dc = c > ac ? c - ac : ac - c;
        s_axis = dc >= dr ? 0 : 1;
    }
    if (s_axis == 0) {
        r = ar;
    } else if (s_axis == 1) {
        c = ac;
    }
    const int steps = s_axis == 0 ? (c > ac ? c - ac : ac - c) : (r > ar ? r - ar : ar - r);
    const int dr = r > ar ? 1 : r < ar ? -1 : 0, dc = c > ac ? 1 : c < ac ? -1 : 0;
    for (int k = 0; k <= steps; k++) {
        const int cell = (ar + dr * k) * n + ac + dc * k;
        if (s_g.mark[cell] == s_from && nono_set(&s_g, cell, (nono_mark_t)s_to)) {
            draw_cell(cell);
        }
    }
}

/**
 * @brief The grid pressed, dragged across or let go: the cells under the finger filled, crossed or
 *        emptied.
 * @param[in] e  the event
 */
static void nn_grid_cb(lv_event_t *e)
{
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (s_anchor >= 0) {
            s_anchor = -1;
            nn_refresh();
        }
        return;
    }
    if (s_making || s_solved) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_area_t a;
    lv_obj_get_coords(s_grid, &a);
    const int col = cell_at(p.x - a.x1), row = cell_at(p.y - a.y1);
    if (col < 0 || row < 0) {
        return;
    }
    const int cell = row * s_g.n + col;
    if (code == LV_EVENT_PRESSED) {
        const uint8_t mode = s_cross_mode ? NONO_CROSS : NONO_FILL;
        s_anchor = cell;
        s_axis = -1;
        s_from = s_g.mark[cell];
        s_to = s_from == mode ? NONO_BLANK : mode;
        paint_to(cell);
    } else if (code == LV_EVENT_PRESSING && s_anchor >= 0) {
        paint_to(cell);
    }
}

/**
 * @brief The cross button: taps cross cells (or fill them again).
 * @param[in] e  the event
 */
static void nn_cross_mode_cb(lv_event_t *e)
{
    s_cross_mode = !s_cross_mode;
    nn_status();
}

/**
 * @brief New game: a new picture of the same size.
 * @param[in] e  the event
 */
static void nn_new_tap_cb(lv_event_t *e)
{
    new_game();
    nn_status();
}

/**
 * @brief A size tab: a new picture of that size.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void nn_level_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > NONO_15 || (s_level == (int)sel && s_g.level == sel)) {
        return;
    }
    if (s_making) {                         /* (one at a time: the tab put back) */
        lv_buttonmatrix_set_button_ctrl(s_tabs, (uint32_t)s_job_level, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    s_level = (int)sel;
    new_game();
    nn_status();
}

/**
 * @brief The clock (counting while a puzzle is going on and the page is shown), and a new picture taken up
 *        once it's made.
 * @param[in] t  the timer
 */
static void nn_poll(lv_timer_t *t)
{
    const int64_t now = esp_timer_get_time();
    if (s_made && s_anchor < 0) {
        s_g = s_job;
        s_made = false;
        s_ms = 0;
        s_was_solved = false;
        build_board();
        nn_refresh();
    } else if (!s_making && !s_solved) {
        s_ms += (uint32_t)((now - s_tick_us) / 1000);
    }
    s_tick_us = now;
    nn_status();
}

/**
 * @brief A row clue's width in lv_font_montserrat_16, px (near enough: digits and gaps).
 * @param[in] i  the row
 * @return px
 */
static int row_clue_w(int i)
{
    int w = 0;
    for (int k = 0; k < s_g.row_cnt[i]; k++) {
        w += (s_g.row_clue[i][k] >= 10 ? 2 : 1) * DIGIT_W + (k ? SEP_W : 0);
    }
    return w ? w : DIGIT_W;
}

/**
 * @brief (Re)builds the clues and the grid for s_g.
 */
static void build_board(void)
{
    if (s_board) {
        lv_obj_delete(s_board);
    }
    const int n = s_g.n;
    const lv_font_t *font = &lv_font_montserrat_16;
    const int line_h = lv_font_get_line_height(font);
    int rw = 0, kmax = 1;
    for (int i = 0; i < n; i++) {
        rw = row_clue_w(i) > rw ? row_clue_w(i) : rw;
        kmax = s_g.col_cnt[i] > kmax ? s_g.col_cnt[i] : kmax;
    }
    rw += 12;
    const int ch = kmax * line_h + 8, gaps = (n - 1) / 5 * BLOCK_GAP;
    s_pitch = (AREA_W - rw - gaps) / n;
    s_pitch = (AREA_H - ch - gaps) / n < s_pitch ? (AREA_H - ch - gaps) / n : s_pitch;
    s_pitch = s_pitch > 84 ? 84 : s_pitch;          /* (5 x 5: big cells, not the whole screen) */
    const int gw = cell_pos(n - 1) + s_pitch, bw = rw + gw, bh = ch + gw;
    s_board = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, bw, bh);
    lv_obj_set_pos(s_board, (SCR_W - bw) / 2 - rw / 4, AREA_Y + (AREA_H - bh) / 2);   /* (the grid nearer the middle) */
    lv_obj_set_scrollable(s_board, false);
    for (int i = 0; i < n; i++) {
        char text[3 * NONO_CLUES + 4];
        int k = 0;
        lv_obj_t *l = make_label(s_board, font, C_TEXT);    /* the row's clue: right-aligned, by the row */
        text[0] = 0;
        for (int j = 0; j < s_g.row_cnt[i]; j++) {
            k += snprintf(text + k, sizeof(text) - (size_t)k, j ? "  %u" : "%u", s_g.row_clue[i][j]);
        }
        lv_label_set_text(l, s_g.row_cnt[i] ? text : "0");
        lv_obj_set_width(l, rw - 10);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(l, 0, ch + cell_pos(i) + (s_pitch - CELL_GAP - line_h) / 2);
        s_row_clue[i] = l;
        l = make_label(s_board, font, C_TEXT);              /* the column's: stacked, down to the grid */
        k = 0;
        text[0] = 0;
        for (int j = 0; j < s_g.col_cnt[i]; j++) {
            k += snprintf(text + k, sizeof(text) - (size_t)k, j ? "\n%u" : "%u", s_g.col_clue[i][j]);
        }
        lv_label_set_text(l, s_g.col_cnt[i] ? text : "0");
        lv_obj_set_style_text_line_space(l, 0, 0);
        lv_obj_set_width(l, s_pitch - CELL_GAP);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        const int lines = s_g.col_cnt[i] ? s_g.col_cnt[i] : 1;
        lv_obj_set_pos(l, rw + cell_pos(i), ch - 6 - lines * line_h);
        s_col_clue[i] = l;
    }
    s_grid = lv_obj_create(s_board);
    lv_obj_remove_style_all(s_grid);
    lv_obj_set_size(s_grid, gw, gw);
    lv_obj_set_pos(s_grid, rw, ch);
    lv_obj_set_scrollable(s_grid, false);
    lv_obj_set_clickable(s_grid, true);
    lv_obj_add_event_cb(s_grid, nn_grid_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_grid, nn_grid_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(s_grid, nn_grid_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(s_grid, nn_grid_cb, LV_EVENT_PRESS_LOST, NULL);
    for (int c = 0; c < n * n; c++) {
        lv_obj_t *o = lv_obj_create(s_grid);
        s_cell[c] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, s_pitch - CELL_GAP, s_pitch - CELL_GAP);
        lv_obj_set_pos(o, cell_pos(c % n), cell_pos(c / n));
        lv_obj_set_style_radius(o, s_pitch / 8, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_set_scrollable(o, false);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
        s_x[c] = make_label(o, s_pitch >= 40 ? &lv_font_montserrat_24 : &lv_font_montserrat_16, C_MUTED);
        lv_label_set_text(s_x[c], LV_SYMBOL_CLOSE);
        lv_obj_center(s_x[c]);
    }
    lv_buttonmatrix_set_button_ctrl(s_tabs, s_g.level, LV_BUTTONMATRIX_CTRL_CHECKED);
}

/* (documented in ui_nono.h) */
void nono_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {                       /* (the first: made here, at start-up) */
        nono_init(&s_g, (nono_level_t)s_level, esp_random());
        s_started = true;
    }
    s_scr = scr;
    s_board = NULL;
    s_grid = NULL;
    s_anchor = -1;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Nonogram");
    lv_obj_set_pos(t, 150, 20);
    s_cross_btn = make_btn(scr, 556, 10, 72, 52, LV_SYMBOL_CLOSE, &lv_font_montserrat_24, nn_cross_mode_cb, NULL);
    lv_obj_set_style_bg_color(s_cross_btn, C_ACCENT, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(s_cross_btn, lv_color_white(), LV_STATE_CHECKED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, nn_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, LEVEL_MAP, s_g.level);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, nn_level_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the clock and the status: centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 24, 0);
    s_time = make_label(row, &lv_font_montserrat_22, C_MUTED);
    lv_obj_set_style_min_width(s_time, 80, 0);
    s_status = make_label(row, &lv_font_montserrat_20, C_TEXT);

    build_board();
    s_was_solved = is_nono_solved(&s_g);
    s_timer = lv_timer_create(nn_poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    nn_refresh();
}

/* (documented in ui_nono.h) */
void nono_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        s_tick_us = esp_timer_get_time();
        nn_refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_nono.h) */
bool is_nono_in_progress(void)
{
    if (!s_started || is_nono_solved(&s_g)) {
        return false;
    }
    for (int c = 0; c < s_g.n * s_g.n; c++) {
        if (s_g.mark[c] != NONO_BLANK) {
            return true;
        }
    }
    return false;
}

/* (documented in ui_nono.h) */
void nono_ui_dump(games_dump_fn out)
{
    const int n = s_g.n;
    out("MINI nonogram size=%d solved=%d crossmode=%d time=%u busy=%d\n", n, s_solved, s_cross_mode,
        (unsigned)(s_ms / 1000), s_making);
    for (int k = 0; k < 2 * n; k++) {
        const bool is_col = k >= n;
        const int i = k % n, cnt = is_col ? s_g.col_cnt[i] : s_g.row_cnt[i];
        char line[NONO_CLUES * 3 + 2];
        int len = 0;
        line[0] = 0;
        for (int j = 0; j < cnt; j++) {
            len += snprintf(line + len, sizeof(line) - (size_t)len, " %d", is_col ? s_g.col_clue[i][j] : s_g.row_clue[i][j]);
        }
        out("CLUE %s %d%s\n", is_col ? "col" : "row", i, cnt ? line : " 0");
    }
    for (int row = 0; row < n; row++) {
        char line[NONO_MAX + 1];
        for (int c = 0; c < n; c++) {
            const int m = s_g.mark[row * n + c];
            line[c] = m == NONO_FILL ? '#' : m == NONO_CROSS ? 'x' : '.';
        }
        line[n] = 0;
        out("ROW %s\n", line);
    }
    games_dump_tap(out, s_cell[0], s_cell[1], s_cell[n]);
}
