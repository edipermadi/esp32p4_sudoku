/**
 * @file ui_five.c
 * @ingroup ui_five
 * @brief The Five in a row screen: the board (drawn by hand), the mark and the stone, the opponent tabs, Undo
 *        and New game; the board's own moves searched in a task on core 0.
 */
#include "ui_five.h"
#include "ui_internal.h"
#include "five_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void five_board_cb(lv_event_t *e);
static void five_draw_cb(lv_event_t *e);
static void five_undo_tap_cb(lv_event_t *e);
static void five_new_tap_cb(lv_event_t *e);
static void five_mode_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);
static void redraw_point(int cell);

#define PITCH    36                     /**< between points, px */
#define MARGIN   22                     /**< the board's edge to the outer lines */
#define BOARD_S  ((FIVE_N - 1) * PITCH + 2 * MARGIN)   /**< the board's side */
#define BOARD_Y  166                    /**< its top */
#define STONE_R  16                     /**< a stone's radius */
#define POLL_MS  40                     /**< the board's move looked for */
#define THINK_MS 450                    /**< the board's move shown no sooner than this after yours */
#define WOOD     0xDCB468               /**< the board */
#define INK      0x4A3418               /**< its lines */

/** the opponent tabs: mode 0 is two players, 1..3 the board at FIVE_EASY..FIVE_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static five_t s_g;                      /**< the game */
static bool s_started;                  /**< s_g is set up (the first look) */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static int s_first;                     /**< who began this game: 0 black, 1 white (alternates) */
static int s_mark = -1;                 /**< the point marked by a first tap, -1: none */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its move is ready (s_ai_cell) */
static volatile int s_ai_cell;          /**< the move it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static five_t s_job;                    /**< the position it searches */
static five_level_t s_job_level;        /**< at what strength */
static int64_t s_asked_us;              /**< when it was asked (THINK_MS) */

/* the screen */
static lv_obj_t *s_board;               /**< the board (drawn by five_draw_cb()) */
static lv_obj_t *s_status;              /**< "Your turn", "Black wins!" ... */
static lv_obj_t *s_status_stone;        /**< the colour to move (or that won) */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */

/**
 * @brief The board plays a colour in this game.
 * @return true if so (any mode but two players)
 */
static bool vs_board(void)
{
    return s_mode > 0;
}

/**
 * @brief It's the board's turn (against it, the game going on).
 * @return true if so
 */
static bool boards_turn(void)
{
    return vs_board() && five_result(&s_g) < 0 && five_turn(&s_g) == 1;
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the move in s_ai_cell.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    const int cell = five_best_move(&s_job, s_job_level, esp_random(), &nodes);
    printf("five: %s move %d, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], cell,
           (unsigned)nodes, (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_ai_cell = cell;
    s_done = true;
    s_busy = false;
    vTaskDelete(NULL);
}

/**
 * @brief Starts the board's search, if it's its turn and none is running.
 */
static void think(void)
{
    if (!boards_turn() || s_busy || (s_done && s_job_gen == s_gen)) {
        return;
    }
    s_job = s_g;
    s_job_level = (five_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    s_asked_us = esp_timer_get_time();
    if (xTaskCreatePinnedToCore(think_task, "five", 8192, NULL, 2, NULL, 0) != pdPASS) {
        s_busy = false;                     /* (tried again at the next poll) */
    }
}

/**
 * @brief A new game, the other colour beginning (black the first time).
 */
static void new_game(void)
{
    s_first = s_started ? s_first ^ 1 : 0;
    s_started = true;
    five_init(&s_g, s_first);
    s_mark = -1;
    s_gen++;
    s_done = false;
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  five_result()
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
 * @brief A stone put down (yours or the board's): the sounds; the redraw: the stone, the mark and the
 *        previous stone's dot (the whole board for a win's rings).
 */
static void played(void)
{
    redraw_point(s_mark);
    s_mark = -1;
    redraw_point(s_g.hist[s_g.moves - 1]);
    redraw_point(s_g.moves > 1 ? s_g.hist[s_g.moves - 2] : -1);
    if (five_result(&s_g) >= 0 && s_board) {
        lv_obj_invalidate(s_board);
    }
    sfx_play(SFX_TOUCH);
    refresh();
    end_sound(five_result(&s_g));
}

/**
 * @brief A point's centre on the board.
 * @param[in] i  its column (or row)
 * @return px from the board's left (or top)
 */
static int point_px(int i)
{
    return MARGIN + i * PITCH;
}

/**
 * @brief Marks a point's square for redrawing (the stone, its shadow, a ring), not the whole board: a full
 *        board of stones takes about 50 ms to draw.
 * @param[in] cell  the point (-1: nothing)
 */
static void redraw_point(int cell)
{
    if (cell < 0 || !s_board) {
        return;
    }
    lv_area_t co;
    lv_obj_get_coords(s_board, &co);
    const int x = co.x1 + point_px(cell % FIVE_N), y = co.y1 + point_px(cell / FIVE_N), r = STONE_R + 10;
    lv_area_t a = {x - r, y - r, x + r, y + r};
    lv_obj_invalidate_area(s_board, &a);
}

/**
 * @brief A stone drawn.
 * @param[in] layer  where
 * @param[in] x  its centre, px on the screen
 * @param[in] y  ...
 * @param[in] who  0 black, 1 white
 * @param[in] opa  how solid (the mark is half)
 */
static void draw_stone(lv_layer_t *layer, int x, int y, int who, lv_opa_t opa)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_opa = opa;
    d.bg_color = lv_color_hex(who ? 0xF6F6F2 : 0x1C1C1C);
    d.border_width = who ? 1 : 0;
    d.border_color = lv_color_hex(0x8A8A80);
    d.border_opa = opa;
    d.shadow_width = opa == LV_OPA_COVER ? 6 : 0;
    d.shadow_offset_x = d.shadow_offset_y = 2;
    d.shadow_opa = LV_OPA_40;
    d.shadow_color = lv_color_black();
    const lv_area_t a = {x - STONE_R, y - STONE_R, x + STONE_R, y + STONE_R};
    lv_draw_rect(layer, &d, &a);
}

/**
 * @brief Draws the board: the lines, the five star points, the stones, the last stone's dot, the winning
 *        line's rings and the mark.
 * @param[in] e  the event (LV_EVENT_DRAW_MAIN_END)
 */
static void five_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t co;
    lv_obj_get_coords(s_board, &co);
    const int x0 = co.x1, y0 = co.y1, far = point_px(FIVE_N - 1);
    lv_draw_line_dsc_t ln;
    lv_draw_line_dsc_init(&ln);
    ln.color = lv_color_hex(INK);
    for (int i = 0; i < FIVE_N; i++) {
        ln.width = i == 0 || i == FIVE_N - 1 ? 2 : 1;
        ln.p1.x = x0 + point_px(0);
        ln.p2.x = x0 + far;
        ln.p1.y = ln.p2.y = y0 + point_px(i);
        lv_draw_line(layer, &ln);
        ln.p1.y = y0 + point_px(0);
        ln.p2.y = y0 + far;
        ln.p1.x = ln.p2.x = x0 + point_px(i);
        lv_draw_line(layer, &ln);
    }
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = lv_color_hex(INK);
    static const uint8_t STAR[5][2] = {{3, 3}, {3, 11}, {7, 7}, {11, 3}, {11, 11}};
    for (int i = 0; i < 5; i++) {
        const int x = x0 + point_px(STAR[i][1]), y = y0 + point_px(STAR[i][0]);
        const lv_area_t a = {x - 4, y - 4, x + 4, y + 4};
        lv_draw_rect(layer, &d, &a);
    }
    const int last = s_g.moves ? s_g.hist[s_g.moves - 1] : -1;
    for (int c = 0; c < FIVE_CELLS; c++) {
        const int who = five_cell(&s_g, c);
        if (who < 0) {
            continue;
        }
        const int x = x0 + point_px(c % FIVE_N), y = y0 + point_px(c / FIVE_N);
        draw_stone(layer, x, y, who, LV_OPA_COVER);
        if (is_five_win_cell(&s_g, c)) {
            lv_draw_rect_dsc_t r;
            lv_draw_rect_dsc_init(&r);
            r.radius = LV_RADIUS_CIRCLE;
            r.bg_opa = LV_OPA_TRANSP;
            r.border_width = 4;
            r.border_color = C_RED;
            const lv_area_t a = {x - STONE_R - 2, y - STONE_R - 2, x + STONE_R + 2, y + STONE_R + 2};
            lv_draw_rect(layer, &r, &a);
        } else if (c == last) {
            d.bg_color = C_RED;
            const lv_area_t a = {x - 5, y - 5, x + 5, y + 5};
            lv_draw_rect(layer, &d, &a);
        }
    }
    if (s_mark >= 0 && five_cell(&s_g, s_mark) < 0) {
        draw_stone(layer, x0 + point_px(s_mark % FIVE_N), y0 + point_px(s_mark / FIVE_N), five_turn(&s_g), LV_OPA_50);
    }
}

/**
 * @brief Draws the status line and Undo from the game (the board: redraw_point(), or invalidated whole by the
 *        caller).
 */
static void refresh(void)
{
    if (!s_board) {
        return;
    }
    const int r = five_result(&s_g);
    int who = five_turn(&s_g);
    const char *text;
    if (r < 0) {
        if (vs_board() && who == 1) {
            text = "The board is thinking ...";
        } else if (s_mark >= 0) {
            text = "Tap the stone again to put it down";
        } else if (vs_board()) {
            text = "Your turn: tap a point";
        } else {
            text = who ? "White's turn" : "Black's turn";
        }
    } else if (r == 2) {
        text = "A draw: the board is full";
    } else {
        who = r;
        text = vs_board() ? (r == 0 ? "You win!" : "The board wins") : (r ? "White wins!" : "Black wins!");
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_style_bg_color(s_status_stone, lv_color_hex(who ? 0xF6F6F2 : 0x1C1C1C), 0);
    lv_obj_set_hidden(s_status_stone, r == 2);
    const bool can_undo = vs_board() ? s_g.moves > (s_g.first == 1) : s_g.moves > 0;
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !can_undo);
}

/**
 * @brief Picks up the board's move when it's ready (and THINK_MS has gone by), and starts the search when due.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    if (s_done && (esp_timer_get_time() - s_asked_us) / 1000 >= THINK_MS) {
        s_done = false;
        if (s_job_gen == s_gen && boards_turn() && five_play(&s_g, s_ai_cell)) {
            played();
        }
    }
    think();
}

/**
 * @brief The board tapped: the nearest point marked, or the stone put down on the mark.
 * @param[in] e  the event
 */
static void five_board_cb(lv_event_t *e)
{
    if (boards_turn() || five_result(&s_g) >= 0) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_area_t a;
    lv_obj_get_coords(s_board, &a);
    const int col = (p.x - a.x1 - MARGIN + PITCH / 2) / PITCH, row = (p.y - a.y1 - MARGIN + PITCH / 2) / PITCH;
    if (p.x - a.x1 < MARGIN - PITCH / 2 || p.y - a.y1 < MARGIN - PITCH / 2 || col >= FIVE_N || row >= FIVE_N) {
        return;
    }
    const int cell = row * FIVE_N + col;
    if (!is_five_playable(&s_g, cell)) {
        return;
    }
    if (cell != s_mark) {
        redraw_point(s_mark);
        s_mark = cell;                      /* the first tap: marked */
        redraw_point(s_mark);
        refresh();
        return;
    }
    five_play(&s_g, cell);
    played();
    think();
}

/**
 * @brief Undo: the last move taken back (against the board: its reply too, back to your turn).
 * @param[in] e  the event
 */
static void five_undo_tap_cb(lv_event_t *e)
{
    if (vs_board()) {
        if (s_g.moves <= (s_g.first == 1)) {
            return;
        }
        do {
            five_undo(&s_g);
        } while (s_g.moves && five_turn(&s_g) != 0);
    } else {
        five_undo(&s_g);
    }
    s_mark = -1;
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    lv_obj_invalidate(s_board);
    refresh();
    think();
}

/**
 * @brief New game: the other colour begins.
 * @param[in] e  the event
 */
static void five_new_tap_cb(lv_event_t *e)
{
    new_game();
    lv_obj_invalidate(s_board);
    refresh();
    think();
}

/**
 * @brief An opponent tab: a new game against it.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void five_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 3 || (int)sel == s_mode) {
        return;
    }
    s_mode = (int)sel;
    s_started = false;                      /* (black begins against a new opponent) */
    new_game();
    lv_obj_invalidate(s_board);
    refresh();
    think();
}

/* (documented in ui_five.h) */
void five_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Five in a row");
    lv_obj_set_pos(t, 150, 20);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, five_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, five_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, five_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the status: a stone and a line, centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    s_status_stone = lv_obj_create(row);
    lv_obj_remove_style_all(s_status_stone);
    lv_obj_set_size(s_status_stone, 24, 24);
    lv_obj_set_style_radius(s_status_stone, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_status_stone, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_status_stone, 1, 0);
    lv_obj_set_style_border_color(s_status_stone, lv_color_hex(0x8A8A80), 0);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD_S, BOARD_S);
    lv_obj_set_pos(s_board, (SCR_W - BOARD_S) / 2, BOARD_Y);
    lv_obj_set_style_radius(s_board, 12, 0);
    lv_obj_set_style_bg_opa(s_board, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_board, lv_color_hex(WOOD), 0);
    lv_obj_set_scrollable(s_board, false);
    lv_obj_set_clickable(s_board, true);
    lv_obj_add_event_cb(s_board, five_board_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(s_board, five_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_five.h) */
void five_ui_set_shown(bool shown)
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

/* (documented in ui_five.h) */
bool is_five_in_progress(void)
{
    return s_started && s_g.moves > 0 && five_result(&s_g) < 0;
}

/* (documented in ui_five.h) */
void five_ui_dump(games_dump_fn out)
{
    static const char *const WHO[] = {"black", "white", "draw"};
    const int r = five_result(&s_g);
    out("MINI five mode=%s turn=%s result=%s moves=%d last=%d mark=%d busy=%d\n", games_mode_name(s_mode),
        WHO[five_turn(&s_g)], r < 0 ? "going" : WHO[r], s_g.moves, s_g.moves ? s_g.hist[s_g.moves - 1] : -1, s_mark,
        s_busy || boards_turn());
    for (int row = 0; row < FIVE_N; row++) {
        char line[FIVE_N + 1];
        for (int c = 0; c < FIVE_N; c++) {
            const int cell = row * FIVE_N + c, who = five_cell(&s_g, cell);
            line[c] = who < 0 ? '.' : (char)((who ? 'w' : 'b') - (is_five_win_cell(&s_g, cell) ? 32 : 0));
        }
        line[FIVE_N] = 0;
        out("ROW %s\n", line);
    }
    lv_area_t a;                                    /* the points: the top left one, the step to the next */
    lv_obj_get_coords(s_board, &a);
    out("TAP %d %d %d %d\n", a.x1 + MARGIN, a.y1 + MARGIN, PITCH, PITCH);
}
