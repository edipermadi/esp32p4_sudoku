/**
 * @file ui_dots.c
 * @ingroup ui_dots
 * @brief The Dots and Boxes screen: the dots, lines and boxes, the opponent tabs, the size button, Undo and
 *        New game; the board's lines searched in a task on core 0.
 */
#include "ui_dots.h"
#include "ui_internal.h"
#include "dots_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void dt_board_cb(lv_event_t *e);
static void dt_undo_tap_cb(lv_event_t *e);
static void dt_new_tap_cb(lv_event_t *e);
static void dt_size_tap_cb(lv_event_t *e);
static void dt_mode_cb(lv_event_t *e);
static void dt_poll(lv_timer_t *t);
static void dt_refresh(void);
static void build_board(void);

#define BOARD_Y  172                    /**< the board's top */
#define BOARD_S  528                    /**< its side */
#define MARGIN   34                     /**< from its edge to the outer dots */
#define DOT_D    18                     /**< a dot's diameter */
#define LINE_W   8                      /**< a drawn line's thickness */
#define LAST_W   14                     /**< the latest line's */
#define POLL_MS  40                     /**< the board's line looked for */
#define THINK_MS 450                    /**< the board's line shown no sooner than this after the last one */
#define P1_COLOR 0xF08C2E               /**< player 1's (you against the board) */
#define P2_COLOR 0x8E6BD8               /**< player 2's (the board) */

/** the opponent tabs: mode 0 is two players, 1..3 the board at DOTS_EASY..DOTS_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static dots_t s_g;                      /**< the game */
static bool s_started;                  /**< s_g is set up */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static int s_size = 4;                  /**< boxes a side of the next game */
static int s_first;                     /**< who began this game (alternates) */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its line is ready (s_ai_line) */
static volatile int s_ai_line;          /**< the line it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static dots_t s_job;                    /**< the position it searches */
static dots_level_t s_job_level;        /**< at what strength */
static int64_t s_last_us;               /**< when the last line was drawn (THINK_MS) */

/* the screen */
static lv_obj_t *s_scr;                 /**< the screen */
static lv_obj_t *s_board;               /**< the board (takes the taps) */
static lv_obj_t *s_line[DOTS_MAX_LINES];   /**< its lines */
static lv_obj_t *s_box[DOTS_MAX_BOXES]; /**< its boxes */
static int s_step;                      /**< from one dot to the next, px */
static int s_drawn_size;                /**< the size the board was built for */
static lv_obj_t *s_status;              /**< "Your turn - 3 : 2" ... */
static lv_obj_t *s_status_dot;          /**< the colour to move (or that won) */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_size_btn;            /**< the size button */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_timer_t *s_timer;             /**< dt_poll(), while the page is shown */

/**
 * @brief The board plays a side in this game.
 * @return true if so (any mode but two players)
 */
static bool vs_board(void)
{
    return s_mode > 0;
}

/**
 * @brief A player's colour.
 * @param[in] p  0 or 1
 * @return it
 */
static lv_color_t dt_color(int p)
{
    return lv_color_hex(p ? P2_COLOR : P1_COLOR);
}

/**
 * @brief It's the board's turn (against it, the game going on).
 * @return true if so
 */
static bool boards_turn(void)
{
    return vs_board() && !is_dots_over(&s_g) && s_g.turn == 1;
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the line in s_ai_line.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    const int line = dots_best_move(&s_job, s_job_level, esp_random(), &nodes);
    printf("dots: %s line %d, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], line,
           (unsigned)nodes, (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_ai_line = line;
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
    s_job_level = (dots_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    if (xTaskCreatePinnedToCore(think_task, "dots", 6144, NULL, 2, NULL, 0) != pdPASS) {
        s_busy = false;                     /* (tried again at the next poll) */
    }
}

/**
 * @brief A new game at s_size, the other player beginning (player 1 the first time).
 */
static void new_game(void)
{
    s_first = s_started ? s_first ^ 1 : 0;
    s_started = true;
    dots_init(&s_g, s_size, s_first);
    s_gen++;
    s_done = false;
    s_last_us = esp_timer_get_time();
}

/**
 * @brief The sound for a line: a box won, the game's end.
 * @param[in] won  boxes the line won
 */
static void line_sound(int won)
{
    if (is_dots_over(&s_g)) {
        const int w = dots_winner(&s_g);
        sfx_play(w == 2 ? SFX_UNIT_DONE : vs_board() && w == 1 ? SFX_ERROR : SFX_SOLVED);
    } else if (won) {
        sfx_play(SFX_UNIT_DONE);
    } else {
        sfx_play(SFX_TOUCH);
    }
}

/**
 * @brief Where a line goes on the board.
 * @param[in] l  the line
 * @param[out] x  its middle's x, px from the board's left
 * @param[out] y  its middle's y
 * @param[out] is_h  it's horizontal
 */
static void line_mid(int l, int *x, int *y, bool *is_h)
{
    const int n = s_g.size, H = (n + 1) * n;
    if (l < H) {
        *is_h = true;
        *x = MARGIN + (l % n) * s_step + s_step / 2;
        *y = MARGIN + (l / n) * s_step;
    } else {
        *is_h = false;
        l -= H;
        *x = MARGIN + (l % (n + 1)) * s_step;
        *y = MARGIN + (l / (n + 1)) * s_step + s_step / 2;
    }
}

/**
 * @brief Draws the lines, boxes, status line and Undo from the game.
 */
static void dt_refresh(void)
{
    if (!s_board) {
        return;
    }
    const int lines = dots_lines(&s_g), last = s_g.moves ? s_g.hist[s_g.moves - 1] : -1;
    int who_drew[DOTS_MAX_LINES];
    for (int l = 0; l < lines; l++) {
        who_drew[l] = -1;
    }
    for (int m = 0; m < s_g.moves; m++) {
        who_drew[s_g.hist[m]] = s_g.who[m];
    }
    for (int l = 0; l < lines; l++) {
        int x, y;
        bool is_h;
        line_mid(l, &x, &y, &is_h);
        const int w = l == last ? LAST_W : who_drew[l] >= 0 ? LINE_W : 4;
        const int len = s_step - DOT_D;
        lv_obj_t *o = s_line[l];
        lv_obj_set_size(o, is_h ? len : w, is_h ? w : len);
        lv_obj_set_pos(o, x - (is_h ? len : w) / 2, y - (is_h ? w : len) / 2);
        lv_obj_set_style_bg_color(o, who_drew[l] >= 0 ? dt_color(who_drew[l]) : C_CARD2, 0);
    }
    for (int b = 0; b < s_g.size * s_g.size; b++) {
        const int o = s_g.owner[b];
        lv_obj_set_style_bg_opa(s_box[b], o >= 0 ? LV_OPA_50 : LV_OPA_TRANSP, 0);
        if (o >= 0) {
            lv_obj_set_style_bg_color(s_box[b], dt_color(o), 0);
        }
    }
    char text[64];
    int who = s_g.turn;
    const unsigned a = s_g.score[0], b = s_g.score[1];
    if (is_dots_over(&s_g)) {
        const int w = dots_winner(&s_g);
        who = w < 2 ? w : who;
        if (w == 2) {
            snprintf(text, sizeof(text), "A draw, %u - %u", a, b);
        } else if (vs_board()) {
            snprintf(text, sizeof(text), w ? "The board wins, %u - %u" : "You win, %u - %u!", w ? b : a, w ? a : b);
        } else {
            snprintf(text, sizeof(text), "Player %d wins, %u - %u!", w + 1, w ? b : a, w ? a : b);
        }
    } else if (vs_board()) {
        snprintf(text, sizeof(text), "%s  -  you %u : %u board", who ? "The board is thinking ..." : "Your turn", a, b);
    } else {
        snprintf(text, sizeof(text), "Player %d's turn  -  %u : %u", who + 1, a, b);
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_style_bg_color(s_status_dot, dt_color(who), 0);
    lv_obj_set_hidden(s_status_dot, is_dots_over(&s_g) && dots_winner(&s_g) == 2);
    bool can_undo = s_g.moves > 0;
    if (vs_board()) {
        can_undo = false;
        for (int m = 0; m < s_g.moves; m++) {
            can_undo = can_undo || s_g.who[m] == 0;
        }
    }
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !can_undo);
    lv_label_set_text_fmt(lv_obj_get_child(s_size_btn, 0), "%d x %d", s_size, s_size);
}

/**
 * @brief Picks up the board's line when it's ready (and THINK_MS has gone by since the last line), and
 *        starts the search when due.
 * @param[in] t  the timer
 */
static void dt_poll(lv_timer_t *t)
{
    if (s_done && (esp_timer_get_time() - s_last_us) / 1000 >= THINK_MS) {
        s_done = false;
        if (s_job_gen == s_gen && boards_turn()) {
            const int won = dots_play(&s_g, s_ai_line);
            if (won >= 0) {
                s_last_us = esp_timer_get_time();
                line_sound(won);
                dt_refresh();
            }
        }
    }
    think();
}

/**
 * @brief The board tapped: the undrawn line nearest the tap drawn.
 * @param[in] e  the event
 */
static void dt_board_cb(lv_event_t *e)
{
    if (boards_turn() || is_dots_over(&s_g)) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_area_t a;
    lv_obj_get_coords(s_board, &a);
    const int px = p.x - a.x1, py = p.y - a.y1;
    int best = -1, best_d = s_step * s_step / 5;    /* (within about 0.45 of a step of its middle) */
    for (int l = 0; l < dots_lines(&s_g); l++) {
        int x, y;
        bool is_h;
        line_mid(l, &x, &y, &is_h);
        const int d = (x - px) * (x - px) + (y - py) * (y - py);
        if (d < best_d) {
            best_d = d;
            best = l;
        }
    }
    if (best < 0 || is_dots_drawn(&s_g, best)) {
        return;
    }
    const int won = dots_play(&s_g, best);
    s_last_us = esp_timer_get_time();
    line_sound(won);
    dt_refresh();
    think();
}

/**
 * @brief Undo: the last line taken back (against the board: back to your turn before your last line).
 * @param[in] e  the event
 */
static void dt_undo_tap_cb(lv_event_t *e)
{
    if (vs_board()) {
        bool mine = false;
        for (int m = 0; m < s_g.moves; m++) {
            mine = mine || s_g.who[m] == 0;
        }
        if (!mine) {
            return;
        }
        while (dots_undo(&s_g) && s_g.turn != 0) {
        }
    } else {
        dots_undo(&s_g);
    }
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    s_last_us = esp_timer_get_time();
    dt_refresh();
    think();
}

/**
 * @brief New game: the other player begins.
 * @param[in] e  the event
 */
static void dt_new_tap_cb(lv_event_t *e)
{
    new_game();
    dt_refresh();
    think();
}

/**
 * @brief The size button: the next size (3 x 3, 4 x 4, 5 x 5), a new game.
 * @param[in] e  the event
 */
static void dt_size_tap_cb(lv_event_t *e)
{
    s_size = s_size >= DOTS_MAX_SIZE ? 3 : s_size + 1;
    new_game();
    build_board();
    dt_refresh();
    think();
}

/**
 * @brief An opponent tab: a new game against it.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void dt_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 3 || (int)sel == s_mode) {
        return;
    }
    s_mode = (int)sel;
    s_started = false;                      /* (you begin against a new opponent) */
    new_game();
    dt_refresh();
    think();
}

/**
 * @brief (Re)builds the dots, lines and boxes for s_g's size.
 */
static void build_board(void)
{
    if (s_board && s_drawn_size == s_g.size) {
        return;
    }
    if (s_board) {
        lv_obj_delete(s_board);
    }
    const int n = s_g.size;
    s_drawn_size = n;
    s_step = (BOARD_S - 2 * MARGIN) / n;
    s_board = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD_S, BOARD_S);
    lv_obj_set_pos(s_board, (SCR_W - BOARD_S) / 2, BOARD_Y);
    lv_obj_set_scrollable(s_board, false);
    lv_obj_set_clickable(s_board, true);
    lv_obj_add_event_cb(s_board, dt_board_cb, LV_EVENT_CLICKED, NULL);
    for (int b = 0; b < n * n; b++) {
        lv_obj_t *o = lv_obj_create(s_board);
        s_box[b] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_size(o, s_step - LINE_W, s_step - LINE_W);
        lv_obj_set_pos(o, MARGIN + (b % n) * s_step + LINE_W / 2, MARGIN + (b / n) * s_step + LINE_W / 2);
        lv_obj_set_style_radius(o, 6, 0);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    }
    for (int l = 0; l < 2 * n * (n + 1); l++) {
        lv_obj_t *o = lv_obj_create(s_board);
        s_line[l] = o;
        lv_obj_remove_style_all(o);
        lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    }
    for (int r = 0; r <= n; r++) {
        for (int c = 0; c <= n; c++) {
            lv_obj_t *d = lv_obj_create(s_board);
            lv_obj_remove_style_all(d);
            lv_obj_set_size(d, DOT_D, DOT_D);
            lv_obj_set_pos(d, MARGIN + c * s_step - DOT_D / 2, MARGIN + r * s_step - DOT_D / 2);
            lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(d, C_TEXT, 0);
            lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
        }
    }
}

/* (documented in ui_dots.h) */
void dots_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    s_scr = scr;
    s_board = NULL;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Dots and Boxes");
    lv_obj_set_pos(t, 150, 20);
    s_size_btn = make_btn(scr, 456, 10, 92, 52, "4 x 4", &lv_font_montserrat_18, dt_size_tap_cb, NULL);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, dt_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, dt_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, dt_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the status: a dot and a line, centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    s_status_dot = lv_obj_create(row);
    lv_obj_remove_style_all(s_status_dot);
    lv_obj_set_size(s_status_dot, 22, 22);
    lv_obj_set_style_radius(s_status_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_status_dot, LV_OPA_COVER, 0);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);

    build_board();
    s_timer = lv_timer_create(dt_poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    dt_refresh();
}

/* (documented in ui_dots.h) */
void dots_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        dt_refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_dots.h) */
bool is_dots_in_progress(void)
{
    return s_started && s_g.moves > 0 && !is_dots_over(&s_g);
}

/* (documented in ui_dots.h) */
void dots_ui_dump(games_dump_fn out)
{
    const int n = s_g.size, H = (n + 1) * n;
    const bool over = is_dots_over(&s_g);
    out("MINI dots mode=%s size=%d turn=%d score=%d:%d moves=%d result=%s busy=%d\n", games_mode_name(s_mode), n,
        s_g.turn + 1, s_g.score[0], s_g.score[1], s_g.moves,
        !over ? "going" : dots_winner(&s_g) == 2 ? "draw" : dots_winner(&s_g) ? "2" : "1", s_busy || boards_turn());
    for (int r = 0; r <= 2 * n; r++) {              /* dots '+', lines '-' '|' drawn or '.' not, boxes '1' '2' or 'o' */
        char line[2 * DOTS_MAX_SIZE + 2];
        for (int c = 0; c <= 2 * n; c++) {
            if (r % 2 == 0) {
                line[c] = c % 2 == 0 ? '+' : is_dots_drawn(&s_g, (r / 2) * n + c / 2) ? '-' : '.';
            } else if (c % 2 == 0) {
                line[c] = is_dots_drawn(&s_g, H + (r / 2) * (n + 1) + c / 2) ? '|' : '.';
            } else {
                const int o = s_g.owner[(r / 2) * n + c / 2];
                line[c] = o < 0 ? 'o' : (char)('1' + o);
            }
        }
        line[2 * n + 1] = 0;
        out("ROW %s\n", line);
    }
    lv_area_t a;                                    /* the dots: the top left one, the step to the next */
    lv_obj_get_coords(s_board, &a);
    out("TAP %d %d %d %d\n", a.x1 + MARGIN, a.y1 + MARGIN, s_step, s_step);
}
