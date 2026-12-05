/**
 * @file ui_four.c
 * @ingroup ui_four
 * @brief The Four in a row screen: the board, the falling disc, the opponent tabs, Undo and New game; the
 *        board's own moves searched in a task on core 0.
 */
#include "ui_four.h"
#include "ui_internal.h"
#include "four_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void four_col_cb(lv_event_t *e);
static void four_undo_tap_cb(lv_event_t *e);
static void four_new_tap_cb(lv_event_t *e);
static void four_mode_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);
static void drop_anim(int col, int row);

#define CELL     84                     /**< a cell's side, px */
#define HOLE     70                     /**< a hole's (and a disc's) diameter, px */
#define PAD      12                     /**< the board's edge around the cells */
#define BOARD_W  (FOUR_COLS * CELL + 2 * PAD)   /**< the board's size */
#define BOARD_H  (FOUR_ROWS * CELL + 2 * PAD)
#define BOARD_Y  164                    /**< its top */
#define POLL_MS  40                     /**< the board's move looked for */
#define THINK_MS 450                    /**< the board's move shown no sooner than this after yours (Easy's is instant) */
#define YELLOW   0xF5C518               /**< yellow's discs (red's are C_RED) */

/** the opponent tabs: mode 0 is two players, 1..3 the board at FOUR_EASY..FOUR_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static four_t s_g;                      /**< the game */
static bool s_started;                  /**< s_g is set up (the first look) */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static int s_first;                     /**< who began this game: 0 red, 1 yellow (alternates) */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its move is ready (s_ai_col) */
static volatile int s_ai_col;           /**< the move it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static four_t s_job;                    /**< the position it searches */
static four_level_t s_job_level;        /**< at what strength */
static int64_t s_asked_us;              /**< when it was asked (THINK_MS) */

/* the screen */
static lv_obj_t *s_board;               /**< the board (the accent colour) */
static lv_obj_t *s_hole[FOUR_COLS][FOUR_ROWS];   /**< its holes, [col][row], row 0 at the bottom */
static lv_obj_t *s_faller;              /**< the disc falling (hidden between drops) */
static lv_obj_t *s_status;              /**< "Your turn", "Red wins!" ... */
static lv_obj_t *s_status_disc;         /**< the colour to move (or that won) */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */
static bool s_falling;                  /**< a disc is falling: taps wait */

/**
 * @brief The board plays a colour in this game.
 * @return true if so (any mode but two players)
 */
static bool vs_board(void)
{
    return s_mode > 0;
}

/**
 * @brief A colour's discs.
 * @param[in] who  0 red, 1 yellow
 * @return the colour
 */
static lv_color_t disc_color(int who)
{
    return who ? lv_color_hex(YELLOW) : C_RED;
}

/**
 * @brief It's the board's turn (against it, the game going on).
 * @return true if so
 */
static bool boards_turn(void)
{
    return vs_board() && four_result(&s_g) < 0 && four_turn(&s_g) == 1;
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the move in s_ai_col.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    const int col = four_best_move(&s_job, s_job_level, esp_random(), &nodes);
    printf("four: %s move %d, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], col,
           (unsigned)nodes, (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_ai_col = col;
    s_done = true;
    s_busy = false;
    vTaskDelete(NULL);
}

/**
 * @brief Starts the board's search, if it's its turn and none is running.
 */
static void think(void)
{
    if (!boards_turn() || s_busy || s_falling || (s_done && s_job_gen == s_gen)) {
        return;
    }
    s_job = s_g;
    s_job_level = (four_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    s_asked_us = esp_timer_get_time();
    if (xTaskCreatePinnedToCore(think_task, "four", 4096, NULL, 2, NULL, 0) != pdPASS) {
        s_busy = false;                     /* (tried again at the next poll) */
    }
}

/**
 * @brief A new game, the other colour beginning (red the first time).
 */
static void new_game(void)
{
    s_first = s_started ? s_first ^ 1 : 0;
    s_started = true;
    four_init(&s_g, s_first);
    s_gen++;
    s_done = false;
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  four_result()
 */
static void end_sound(int r)
{
    if (r == 2) {
        sfx_play(SFX_UNIT_DONE);
    } else if (vs_board() && r == 1) {
        sfx_play(SFX_ERROR);                /* the board won */
    } else if (r >= 0) {
        sfx_play(SFX_SOLVED);
    }
}

/**
 * @brief The falling disc landed: it's drawn in its hole, the game's end looked for, the board's turn begun.
 * @param[in] a  the animation
 */
static void four_landed_cb(lv_anim_t *a)
{
    s_falling = false;
    if (s_faller) {
        lv_obj_set_hidden(s_faller, true);
    }
    refresh();
    end_sound(four_result(&s_g));
    think();
}

/**
 * @brief The falling disc's height.
 * @param[in] obj  the disc
 * @param[in] y  its y
 */
static void faller_y_cb(void *obj, int32_t y)
{
    lv_obj_set_y((lv_obj_t *)obj, y);
}

/**
 * @brief Drops the disc just played from above the board into its cell (the cell itself is drawn on landing).
 * @param[in] col  its column
 * @param[in] row  the row it landed on
 */
static void drop_anim(int col, int row)
{
    const int who = four_cell(&s_g, col, row);
    lv_obj_set_style_bg_color(s_faller, disc_color(who), 0);
    lv_obj_set_x(s_faller, PAD + col * CELL + (CELL - HOLE) / 2);
    lv_obj_set_hidden(s_faller, false);
    lv_obj_move_foreground(s_faller);
    const int y_end = PAD + (FOUR_ROWS - 1 - row) * CELL + (CELL - HOLE) / 2;
    s_falling = true;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_faller);
    lv_anim_set_exec_cb(&a, faller_y_cb);
    lv_anim_set_values(&a, PAD - CELL + (CELL - HOLE) / 2, y_end);
    lv_anim_set_duration(&a, 120 + 45 * (FOUR_ROWS - row));
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_completed_cb(&a, four_landed_cb);
    lv_anim_start(&a);
    refresh();                              /* (the status: whose turn now) */
}

/**
 * @brief Draws the holes, the status line and Undo from the game.
 */
static void refresh(void)
{
    if (!s_board) {
        return;
    }
    const int r = four_result(&s_g);
    for (int c = 0; c < FOUR_COLS; c++) {
        for (int row = 0; row < FOUR_ROWS; row++) {
            int who = four_cell(&s_g, c, row);
            if (s_falling && s_g.moves && c == s_g.hist[s_g.moves - 1] && row == s_g.height[c] - 1) {
                who = -1;                   /* (the disc still falling) */
            }
            lv_obj_t *h = s_hole[c][row];
            lv_obj_set_style_bg_color(h, who < 0 ? C_BG : disc_color(who), 0);
            const bool win = !s_falling && is_four_win_cell(&s_g, c, row);
            lv_obj_set_style_border_width(h, win ? 6 : 0, 0);
        }
    }
    const char *text;
    int who = four_turn(&s_g);
    if (s_falling || r < 0) {
        if (s_falling && r >= 0) {
            who = r < 2 ? r : who;
            text = "";
        } else if (vs_board()) {
            text = who == 1 ? "The board is thinking ..." : "Your turn";
        } else {
            text = who ? "Yellow's turn" : "Red's turn";
        }
    } else if (r == 2) {
        text = "A draw: the board is full";
    } else {
        who = r;
        text = vs_board() ? (r == 0 ? "You win!" : "The board wins") : (r ? "Yellow wins!" : "Red wins!");
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_style_bg_color(s_status_disc, disc_color(who), 0);
    lv_obj_set_hidden(s_status_disc, r == 2 && !s_falling);
    const bool can_undo = vs_board() ? (s_g.disc[0] != 0) : s_g.moves > 0;
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !can_undo || s_falling);
}

/**
 * @brief Picks up the board's move when it's ready (and THINK_MS has gone by), and starts the search when due.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    if (s_done && !s_falling && (esp_timer_get_time() - s_asked_us) / 1000 >= THINK_MS) {
        s_done = false;
        if (s_job_gen == s_gen && boards_turn()) {
            const int row = four_play(&s_g, s_ai_col);
            if (row >= 0) {
                sfx_play(SFX_TOUCH);
                drop_anim(s_ai_col, row);
            }
        }
    }
    think();
}

/**
 * @brief A column tapped: your disc dropped into it.
 * @param[in] e  the event (user data: the column)
 */
static void four_col_cb(lv_event_t *e)
{
    const int col = (int)(intptr_t)lv_event_get_user_data(e);
    if (s_falling || boards_turn()) {
        return;
    }
    const int row = four_play(&s_g, col);
    if (row >= 0) {
        drop_anim(col, row);
    }
}

/**
 * @brief Undo: the last move taken back (against the board: its reply too, back to your turn).
 * @param[in] e  the event
 */
static void four_undo_tap_cb(lv_event_t *e)
{
    if (s_falling) {
        return;
    }
    if (vs_board()) {
        if (!s_g.disc[0]) {
            return;
        }
        do {
            four_undo(&s_g);
        } while (s_g.moves && four_turn(&s_g) != 0);
    } else {
        four_undo(&s_g);
    }
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    refresh();
    think();
}

/**
 * @brief New game: the other colour begins.
 * @param[in] e  the event
 */
static void four_new_tap_cb(lv_event_t *e)
{
    if (s_falling) {
        return;
    }
    new_game();
    refresh();
    think();
}

/**
 * @brief An opponent tab: a new game against it.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void four_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 3 || (int)sel == s_mode) {
        return;
    }
    if (s_falling) {                        /* (after the disc lands: the tab put back) */
        lv_buttonmatrix_set_button_ctrl(s_tabs, (uint32_t)s_mode, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    s_mode = (int)sel;
    s_started = false;                      /* (red begins against a new opponent) */
    new_game();
    refresh();
    think();
}

/* (documented in ui_four.h) */
void four_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    s_falling = false;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Four in a row");
    lv_obj_set_pos(t, 150, 20);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, four_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, four_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, four_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the status: a disc and a line, centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    s_status_disc = lv_obj_create(row);
    lv_obj_remove_style_all(s_status_disc);
    lv_obj_set_size(s_status_disc, 24, 24);
    lv_obj_set_style_radius(s_status_disc, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_status_disc, LV_OPA_COVER, 0);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD_W, BOARD_H);
    lv_obj_set_pos(s_board, (SCR_W - BOARD_W) / 2, BOARD_Y);
    lv_obj_set_style_radius(s_board, 18, 0);
    lv_obj_set_style_bg_opa(s_board, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_board, C_ACCENT, 0);
    lv_obj_set_scrollable(s_board, false);
    lv_obj_set_style_clip_corner(s_board, true, 0);
    for (int c = 0; c < FOUR_COLS; c++) {
        for (int r = 0; r < FOUR_ROWS; r++) {
            lv_obj_t *h = lv_obj_create(s_board);
            s_hole[c][r] = h;
            lv_obj_remove_style_all(h);
            lv_obj_set_size(h, HOLE, HOLE);
            lv_obj_set_pos(h, PAD + c * CELL + (CELL - HOLE) / 2, PAD + (FOUR_ROWS - 1 - r) * CELL + (CELL - HOLE) / 2);
            lv_obj_set_style_radius(h, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_opa(h, LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(h, C_TEXT, 0);  /* (the winning line: a ring) */
            lv_obj_remove_flag(h, LV_OBJ_FLAG_CLICKABLE);
        }
    }
    s_faller = lv_obj_create(s_board);
    lv_obj_remove_style_all(s_faller);
    lv_obj_set_size(s_faller, HOLE, HOLE);
    lv_obj_set_style_radius(s_faller, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_faller, LV_OPA_COVER, 0);
    lv_obj_remove_flag(s_faller, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_hidden(s_faller, true);
    for (int c = 0; c < FOUR_COLS; c++) {   /* a column's tap area: the whole column, on top */
        lv_obj_t *z = lv_obj_create(s_board);
        lv_obj_remove_style_all(z);
        lv_obj_set_size(z, CELL, BOARD_H);
        lv_obj_set_pos(z, PAD + c * CELL, 0);
        lv_obj_set_clickable(z, true);
        lv_obj_add_event_cb(z, four_col_cb, LV_EVENT_CLICKED, (void *)(intptr_t)c);
    }

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_four.h) */
void four_ui_set_shown(bool shown)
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

/* (documented in ui_four.h) */
bool is_four_in_progress(void)
{
    return s_started && s_g.moves > 0 && four_result(&s_g) < 0;
}

/* (documented in ui_four.h) */
void four_ui_dump(games_dump_fn out)
{
    static const char *const WHO[] = {"red", "yellow", "draw"};
    const int r = four_result(&s_g);
    out("MINI four mode=%s turn=%s result=%s moves=%d busy=%d\n", games_mode_name(s_mode), WHO[four_turn(&s_g)],
        r < 0 ? "going" : WHO[r], s_g.moves, s_falling || s_busy || boards_turn());
    for (int row = FOUR_ROWS - 1; row >= 0; row--) {
        char line[FOUR_COLS + 1];
        for (int c = 0; c < FOUR_COLS; c++) {
            const int who = four_cell(&s_g, c, row);
            line[c] = who < 0 ? '.' : (char)((who ? 'y' : 'r') - (is_four_win_cell(&s_g, c, row) ? 32 : 0));
        }
        line[FOUR_COLS] = 0;
        out("ROW %s\n", line);
    }
    games_dump_tap(out, s_hole[0][FOUR_ROWS - 1], s_hole[1][FOUR_ROWS - 1], s_hole[0][FOUR_ROWS - 2]);
}
