/**
 * @file ui_peg.c
 * @ingroup ui_peg
 * @brief The Peg solitaire screen: the board, a peg picked and jumped (sliding, the peg jumped shrinking away),
 *        the pattern tabs, Hint (the solver in a task on core 0), Undo and Restart.
 */
#include "ui_peg.h"
#include "ui_internal.h"
#include "peg_core.h"
#include <stdlib.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void pg_hole_cb(lv_event_t *e);
static void pg_hint_tap_cb(lv_event_t *e);
static void pg_undo_tap_cb(lv_event_t *e);
static void pg_restart_tap_cb(lv_event_t *e);
static void pg_board_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);

#define CELL       76                   /**< a hole's square, px */
#define BOARD      (PEG_N * CELL)       /**< the board's side */
#define BOARD_X    ((SCR_W - BOARD) / 2)  /**< its left */
#define BOARD_Y    174                  /**< its top */
#define HOLE       24                   /**< a hole's diameter */
#define PEG        50                   /**< a peg's */
#define DOT        20                   /**< a hole it can jump to: a dot this big */
#define POLL_MS    50                   /**< the hint looked for */
#define SLIDE_MS   240                  /**< a jump's slide */
#define HINT_NODES 250000u              /**< the hint's budget, positions (about 3 s on the board at worst) */
#define WOOD       0xD9B98A             /**< the board */
#define WOOD_DARK  0x6B4A2B             /**< a hole */
#define PEG_COL    0xE0A030             /**< a peg */
#define PEG_RIM    0x9A6A1C

/** the pattern tabs (peg_board_t's order) */
static const char *const BOARD_MAP[] = {"Cross", "Plus", "Fireplace", "Pyramid", "Arrow", "Full", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static peg_t s_g;                       /**< the game */
static bool s_started;                  /**< s_g is set up (the first look) */
static int s_sel = -1;                  /**< the peg picked (-1: none) */

/* the hint: one search at a time, in hint_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its answer is ready */
static volatile int s_answer;           /**< peg_solve()'s: 1 a way (s_hint_jump), 0 none, -1 can't tell */
static peg_jump_t s_hint_jump;          /**< the way's first jump */
static uint64_t s_job;                  /**< the pegs it searches */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by every change: an answer for before is ignored */
static int s_hint = -1;                 /**< what the hint shows: -1 nothing, 0 no way, 1 a jump, 2 can't tell */
static volatile int s_hint_ms = -1;     /**< the last search's time, ms (devctl mini) */
static volatile uint32_t s_hint_nodes;  /**< ... and positions looked at */

/* the screen */
static lv_obj_t *s_board;               /**< the board */
static lv_obj_t *s_cell[PEG_CELLS];     /**< each hole's tap area (NULL: no hole) */
static lv_obj_t *s_peg[PEG_CELLS];      /**< the peg in each */
static lv_obj_t *s_dot[PEG_CELLS];      /**< "it can jump here" */
static lv_obj_t *s_mover;               /**< the peg jumping (hidden between jumps) */
static lv_obj_t *s_status;              /**< "31 pegs left", "Solved!" ... */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_hint_btn;            /**< Hint */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */

/* a jump being shown */
static bool s_moving;                   /**< a peg is jumping: taps wait */
static peg_jump_t s_anim;               /**< the jump */

/**
 * @brief The hint's search (core 0): s_job; the answer in s_answer, s_hint_jump.
 * @param[in] arg  unused
 */
static void hint_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    peg_jump_t j = {0, 0, 0};
    s_answer = peg_solve(s_job, HINT_NODES, &j, &nodes);
    s_hint_ms = (int)((esp_timer_get_time() - t0) / 1000);
    s_hint_nodes = nodes;
    printf("peg: hint %d, %u positions, %d ms, stack left %u\n", s_answer, (unsigned)nodes, s_hint_ms,
           (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_hint_jump = j;
    s_done = true;
    s_busy = false;
    vTaskDelete(NULL);
}

/**
 * @brief Something changed: no peg picked, the hint gone (and a search for before ignored).
 */
static void changed(void)
{
    s_sel = -1;
    s_hint = -1;
    s_gen++;
}

/**
 * @brief The pattern set up again.
 * @param[in] b  the pattern
 */
static void restart(peg_board_t b)
{
    peg_init(&s_g, b);
    s_started = true;
    changed();
}

/**
 * @brief A hole's centre in the board.
 * @param[in] c  the hole
 * @param[out] x  ...
 * @param[out] y  ...
 */
static void hole_xy(int c, int *x, int *y)
{
    *x = c % PEG_N * CELL + CELL / 2;
    *y = c / PEG_N * CELL + CELL / 2;
}

/**
 * @brief The jumping peg's place.
 * @param[in] obj  the mover
 * @param[in] v  0..1024 along the jump
 */
static void slide_cb(void *obj, int32_t v)
{
    int x1, y1, x2, y2;
    hole_xy(s_anim.from, &x1, &y1);
    hole_xy(s_anim.to, &x2, &y2);
    const int lift = (512 - abs(v - 512)) * 10 / 512;   /* (up a little in the middle of the jump) */
    lv_obj_set_pos(obj, x1 + (x2 - x1) * v / 1024 - PEG / 2, y1 + (y2 - y1) * v / 1024 - PEG / 2 - lift);
    if (v >= 512 && !lv_obj_has_flag(s_peg[s_anim.over], LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_set_hidden(s_peg[s_anim.over], true);    /* (the peg jumped over goes, half way) */
        sfx_play(SFX_UNIT_DONE);
    }
}

/**
 * @brief The end's sound.
 */
static void end_sound(void)
{
    const int r = peg_result(s_g.pegs);
    if (r == 0) {
        sfx_play(SFX_SOLVED);
    } else if (r == 1) {
        sfx_play(SFX_UNIT_DONE);
    } else if (r == 2) {
        sfx_play(SFX_ERROR);
    }
}

/**
 * @brief The jump done: played.
 * @param[in] a  the animation
 */
static void slide_done_cb(lv_anim_t *a)
{
    (void)a;
    peg_jump(&s_g, s_anim.from, s_anim.to);
    s_moving = false;
    lv_obj_set_hidden(s_mover, true);
    refresh();
    end_sound();
}

/**
 * @brief Shows a jump: the peg lifted from its hole and slid over the next (the game changes at its end).
 * @param[in] j  the jump
 */
static void start_jump(const peg_jump_t *j)
{
    s_anim = *j;
    s_moving = true;
    changed();
    lv_obj_set_hidden(s_mover, false);
    lv_obj_move_foreground(s_mover);
    sfx_play(SFX_TOUCH);
    refresh();
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_mover);
    lv_anim_set_exec_cb(&a, slide_cb);
    lv_anim_set_values(&a, 0, 1024);
    lv_anim_set_duration(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_completed_cb(&a, slide_done_cb);
    lv_anim_start(&a);
}

/**
 * @brief Draws the pegs, the picked peg and where it can jump, the hint, the status line and the buttons.
 */
static void refresh(void)
{
    if (!s_board) {
        return;
    }
    peg_jump_t j[PEG_MAX_JUMPS];
    const int n = s_moving ? 0 : peg_jumps(s_g.pegs, j);
    uint64_t dest = 0;
    for (int i = 0; i < n; i++) {
        if (j[i].from == s_sel) {
            dest |= 1ull << j[i].to;
        }
    }
    const bool show_hint = s_hint == 1 && s_sel < 0;
    for (int c = 0; c < PEG_CELLS; c++) {
        if (!s_cell[c]) {
            continue;
        }
        const bool peg = (s_g.pegs >> c & 1) && !(s_moving && c == s_anim.from);
        if (!s_moving || c != s_anim.over) {
            lv_obj_set_hidden(s_peg[c], !peg);
        }
        lv_obj_set_style_border_width(s_cell[c], c == s_sel || (show_hint && c == s_hint_jump.from) ? 4 : 0, 0);
        lv_obj_set_style_border_color(s_cell[c], c == s_sel ? C_ACCENT : lv_color_hex(0xF5C518), 0);
        lv_obj_set_hidden(s_dot[c], !(dest >> c & 1) && !(show_hint && c == s_hint_jump.to));
        lv_obj_set_style_bg_color(s_dot[c], show_hint && c == s_hint_jump.to ? lv_color_hex(0xF5C518) : C_ACCENT, 0);
    }
    const int pegs = peg_count(s_g.pegs), r = s_moving ? -1 : peg_result(s_g.pegs);
    static char text[96];
    if (r == 0) {
        snprintf(text, sizeof(text), "Solved! One peg left, in the centre");
    } else if (r == 1) {
        snprintf(text, sizeof(text), "One peg left, but not in the centre");
    } else if (r == 2) {
        snprintf(text, sizeof(text), "No jumps left: %d pegs", pegs);
    } else if (s_busy && s_job_gen == s_gen) {
        snprintf(text, sizeof(text), "Looking for a way ...");
    } else if (s_hint == 0) {
        snprintf(text, sizeof(text), "No way to finish in the centre from here: undo");
    } else if (s_hint == 2) {
        snprintf(text, sizeof(text), "Too many ways to check: undo, or play on");
    } else if (s_hint == 1) {
        snprintf(text, sizeof(text), "Hint: the ringed peg to the yellow dot");
    } else {
        snprintf(text, sizeof(text), "%d pegs left, %d %s", pegs, s_g.moves, s_g.moves == 1 ? "jump" : "jumps");
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !s_g.moves || s_moving);
    lv_obj_set_state(s_hint_btn, LV_STATE_DISABLED, r >= 0 || s_moving || s_busy);
}

/**
 * @brief Picks up the hint's answer when it's ready.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    if (!s_done) {
        return;
    }
    s_done = false;
    if (s_job_gen == s_gen) {
        s_hint = s_answer == 1 ? 1 : s_answer == 0 ? 0 : 2;
        sfx_play(s_hint == 1 ? SFX_TOUCH : SFX_ERROR);
    }
    refresh();
}

/**
 * @brief Hint: the solver started on the pegs as they are.
 * @param[in] e  the event
 */
static void pg_hint_tap_cb(lv_event_t *e)
{
    if (s_moving || s_busy || peg_result(s_g.pegs) >= 0) {
        return;
    }
    changed();
    s_job = s_g.pegs;
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    /* (at the idle task's priority: they share core 0's time, so the idle task still feeds the task watchdog
     * through a long search) */
    if (xTaskCreatePinnedToCore(hint_task, "peg hint", 8192, NULL, tskIDLE_PRIORITY, NULL, 0) != pdPASS) {
        s_busy = false;
    }
    refresh();
}

/**
 * @brief A hole tapped: a peg picked (or another), or the picked one jumped here.
 * @param[in] e  the event (user data: the hole)
 */
static void pg_hole_cb(lv_event_t *e)
{
    const int c = (int)(intptr_t)lv_event_get_user_data(e);
    if (s_moving) {
        return;
    }
    peg_jump_t j[PEG_MAX_JUMPS];
    const int n = peg_jumps(s_g.pegs, j);
    const int from = s_sel >= 0 ? s_sel : s_hint == 1 ? s_hint_jump.from : -1;   /* (the hint's peg: as if picked) */
    for (int i = 0; i < n && from >= 0; i++) {
        if (j[i].from == from && j[i].to == c) {
            start_jump(&j[i]);
            return;
        }
    }
    int pick = -1;
    for (int i = 0; i < n; i++) {
        if (j[i].from == c) {
            pick = c;
        }
    }
    if (pick < 0 && (s_g.pegs >> c & 1)) {
        sfx_play(SFX_ERROR);                /* (a peg with no jump) */
    }
    s_sel = pick == s_sel ? -1 : pick;
    refresh();
}

/**
 * @brief Undo: the last jump taken back.
 * @param[in] e  the event
 */
static void pg_undo_tap_cb(lv_event_t *e)
{
    if (s_moving || !peg_undo(&s_g)) {
        return;
    }
    changed();
    refresh();
}

/**
 * @brief Restart: the pattern set up again.
 * @param[in] e  the event
 */
static void pg_restart_tap_cb(lv_event_t *e)
{
    if (s_moving) {
        return;
    }
    restart(s_g.board);
    refresh();
}

/**
 * @brief A pattern tab: that pattern set up.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void pg_board_cb(lv_event_t *e)
{
    lv_obj_t *tabs = lv_event_get_target_obj(e);
    const uint32_t sel = lv_buttonmatrix_get_selected_button(tabs);
    if (sel >= PEG_BOARDS || (int)sel == (int)s_g.board) {
        return;
    }
    if (s_moving) {                         /* (after the jump: the tab put back) */
        lv_buttonmatrix_set_button_ctrl(tabs, (uint32_t)s_g.board, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    restart((peg_board_t)sel);
    refresh();
}

/**
 * @brief A peg: a ball, lit from the top left.
 * @param[in] parent  where
 * @return the peg
 */
static lv_obj_t *make_peg(lv_obj_t *parent)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, PEG, PEG);
    lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(p, lv_color_hex(0xF6CF72), 0);
    lv_obj_set_style_bg_grad_color(p, lv_color_hex(PEG_COL), 0);
    lv_obj_set_style_bg_grad_dir(p, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_border_width(p, 3, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(PEG_RIM), 0);
    lv_obj_set_style_shadow_width(p, 8, 0);
    lv_obj_set_style_shadow_offset_y(p, 3, 0);
    lv_obj_set_style_shadow_opa(p, LV_OPA_40, 0);
    lv_obj_remove_flag(p, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scrollable(p, false);
    return p;
}

/**
 * @brief A band of the board's cross.
 * @param[in] x  its left, holes
 * @param[in] y  its top, holes
 * @param[in] w  its width, holes
 * @param[in] h  its height, holes
 */
static void make_band(int x, int y, int w, int h)
{
    lv_obj_t *b = lv_obj_create(s_board);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, w * CELL, h * CELL);
    lv_obj_set_pos(b, x * CELL, y * CELL);
    lv_obj_set_style_radius(b, 18, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(WOOD), 0);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
}

/* (documented in ui_peg.h) */
void peg_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        restart(PEG_FULL);
    }
    s_moving = false;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Peg solitaire");
    lv_obj_set_pos(t, 150, 20);
    s_hint_btn = make_btn(scr, 476, 10, 72, 52, SYMBOL_BULB, &font_icons_24, pg_hint_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_hint_btn, LV_OPA_40, LV_STATE_DISABLED);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, pg_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, pg_restart_tap_cb, NULL);

    lv_obj_t *tabs = make_tab_strip(scr, BOARD_MAP, s_g.board);
    lv_obj_set_style_margin_top(tabs, 0, 0);
    lv_obj_set_size(tabs, SCR_W - 24, 44);
    lv_obj_set_pos(tabs, 12, 72);
    lv_obj_add_event_cb(tabs, pg_board_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_status = make_label(scr, &lv_font_montserrat_22, C_TEXT);
    lv_obj_set_width(s_status, SCR_W - 24);
    lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_status, 12, 130);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD, BOARD);
    lv_obj_set_pos(s_board, BOARD_X, BOARD_Y);
    lv_obj_set_scrollable(s_board, false);
    make_band(2, 0, 3, PEG_N);              /* the cross */
    make_band(0, 2, PEG_N, 3);
    for (int c = 0; c < PEG_CELLS; c++) {
        s_cell[c] = NULL;
        if (!is_peg_hole(c % PEG_N, c / PEG_N)) {
            continue;
        }
        lv_obj_t *o = lv_obj_create(s_board);
        s_cell[c] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, CELL - 8, CELL - 8);
        lv_obj_set_pos(o, c % PEG_N * CELL + 4, c / PEG_N * CELL + 4);
        lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_scrollable(o, false);
        lv_obj_set_clickable(o, true);
        lv_obj_add_event_cb(o, pg_hole_cb, LV_EVENT_CLICKED, (void *)(intptr_t)c);
        lv_obj_t *h = lv_obj_create(o);     /* the hole */
        lv_obj_remove_style_all(h);
        lv_obj_set_size(h, HOLE, HOLE);
        lv_obj_center(h);
        lv_obj_set_style_radius(h, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(h, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(h, lv_color_hex(WOOD_DARK), 0);
        lv_obj_remove_flag(h, LV_OBJ_FLAG_CLICKABLE);
        s_peg[c] = make_peg(o);
        lv_obj_center(s_peg[c]);
        lv_obj_t *d = lv_obj_create(o);
        s_dot[c] = d;
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, DOT, DOT);
        lv_obj_center(d);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
    s_mover = make_peg(s_board);
    lv_obj_set_hidden(s_mover, true);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_peg.h) */
void peg_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_peg.h) */
bool is_peg_in_progress(void)
{
    return s_started && s_g.moves > 0 && peg_result(s_g.pegs) < 0;
}

/* (documented in ui_peg.h) */
void peg_ui_dump(games_dump_fn out)
{
    static const char *const RESULT[] = {"solved", "one", "stuck"};
    if (!s_started) {
        return;
    }
    const int r = peg_result(s_g.pegs);
    char hint[16];
    if (s_hint == 1) {
        snprintf(hint, sizeof(hint), "%d>%d", s_hint_jump.from, s_hint_jump.to);
    } else {
        snprintf(hint, sizeof(hint), "%s", s_hint == 0 ? "none" : s_hint == 2 ? "unknown" : "-");
    }
    out("MINI peg board=%s pegs=%d moves=%d result=%s sel=%d hint=%s busy=%d hintms=%d hintnodes=%u\n",
        peg_board_name(s_g.board), peg_count(s_g.pegs), s_g.moves, r < 0 ? "going" : RESULT[r], s_sel, hint,
        s_moving || s_busy, s_hint_ms, (unsigned)s_hint_nodes);
    for (int y = 0; y < PEG_N; y++) {
        char line[PEG_N + 1];
        for (int x = 0; x < PEG_N; x++) {
            const int c = y * PEG_N + x;
            line[x] = !is_peg_hole(x, y) ? '-' : (s_g.pegs >> c & 1) ? 'o' : '.';
        }
        line[PEG_N] = 0;
        out("ROW %s\n", line);
    }
    out("TAP %d %d %d %d\n", BOARD_X + CELL / 2, BOARD_Y + CELL / 2, CELL, CELL);
}
