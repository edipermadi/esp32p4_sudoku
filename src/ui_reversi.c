/**
 * @file ui_reversi.c
 * @ingroup ui_reversi
 * @brief The Reversi screen: the board, the discs turning over, the opponent tabs, Undo and New game; the
 *        board's own moves searched in a task on core 0.
 */
#include "ui_reversi.h"
#include "ui_internal.h"
#include "reversi_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void rv_square_cb(lv_event_t *e);
static void rv_undo_tap_cb(lv_event_t *e);
static void rv_new_tap_cb(lv_event_t *e);
static void rv_mode_cb(lv_event_t *e);
static void rv_poll(lv_timer_t *t);
static void rv_refresh(void);

#define CELL     66                     /**< a square's pitch, px */
#define DISC     54                     /**< a disc's diameter */
#define PAD      8                      /**< the board's edge around the squares */
#define BOARD    (REVERSI_N * CELL + 2 * PAD)   /**< the board's side */
#define BOARD_Y  164                    /**< its top */
#define POLL_MS  40                     /**< the board's move looked for */
#define THINK_MS 450                    /**< the board's move shown no sooner than this after yours */
#define FLIP_MS  260                    /**< a disc turning over */
#define FELT     0x2E8B57               /**< the squares' green */
#define FELT_DK  0x1D5E3A               /**< the lines between them */
#define BLACK    0x202020               /**< black's discs */
#define WHITE    0xF4F4F4               /**< white's */

/** the opponent tabs: mode 0 is two players, 1..3 the board at REVERSI_EASY..REVERSI_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static reversi_t s_g;                   /**< the game */
static bool s_started;                  /**< s_g is set up */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static int s_human;                     /**< against the board, your colour: 0 black, 1 white (New game swaps) */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its move is ready (s_ai_sq) */
static volatile int s_ai_sq;            /**< the move it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static reversi_t s_job;                 /**< the position it searches */
static reversi_level_t s_job_level;     /**< at what strength */
static int64_t s_asked_us;              /**< when it was asked (THINK_MS) */

/* the screen */
static lv_obj_t *s_board;               /**< the board */
static lv_obj_t *s_disc[REVERSI_SQUARES];   /**< each square's disc (hidden: empty) */
static lv_obj_t *s_dot[REVERSI_SQUARES];    /**< each square's "you can play here" dot */
static lv_obj_t *s_count[2];            /**< the disc counts */
static lv_obj_t *s_status;              /**< "Your turn", "White wins!" ... */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_timer_t *s_timer;             /**< rv_poll(), while the page is shown */
static int s_flipping;                  /**< discs still turning over: taps and the board wait */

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
 * @param[in] who  0 black, 1 white
 * @return the colour
 */
static lv_color_t disc_color(int who)
{
    return lv_color_hex(who ? WHITE : BLACK);
}

/**
 * @brief It's the board's turn (against it, the game going on).
 * @return true if so
 */
static bool boards_turn(void)
{
    return vs_board() && reversi_result(&s_g) < 0 && reversi_turn(&s_g) != s_human;
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the move in s_ai_sq.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    const int sq = reversi_best_move(&s_job, s_job_level, esp_random(), &nodes);
    printf("reversi: %s move %d, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], sq,
           (unsigned)nodes, (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_ai_sq = sq;
    s_done = true;
    s_busy = false;
    vTaskDelete(NULL);
}

/**
 * @brief Starts the board's search, if it's its turn and none is running.
 */
static void think(void)
{
    if (!boards_turn() || s_busy || s_flipping || (s_done && s_job_gen == s_gen)) {
        return;
    }
    s_job = s_g;
    s_job_level = (reversi_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    s_asked_us = esp_timer_get_time();
    if (xTaskCreatePinnedToCore(think_task, "reversi", 6144, NULL, 2, NULL, 0) != pdPASS) {
        s_busy = false;                     /* (tried again at the next poll) */
    }
}

/**
 * @brief A new game: black begins.
 */
static void new_game(void)
{
    s_started = true;
    reversi_init(&s_g);
    s_gen++;
    s_done = false;
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  reversi_result()
 */
static void end_sound(int r)
{
    if (r == 2) {
        sfx_play(SFX_UNIT_DONE);
    } else if (vs_board() && r >= 0 && r != s_human) {
        sfx_play(SFX_ERROR);                /* the board won */
    } else if (r >= 0) {
        sfx_play(SFX_SOLVED);
    }
}

/**
 * @brief A disc turning over: its width shrinks to nothing and grows back, its colour changing halfway.
 * @param[in] obj  the disc (user data: its new colour, 0 or 1)
 * @param[in] v  -DISC..DISC
 */
static void flip_exec_cb(void *obj, int32_t v)
{
    lv_obj_t *d = (lv_obj_t *)obj;
    const int who = (int)(intptr_t)lv_obj_get_user_data(d);
    const int w = v < 0 ? -v : v;
    lv_obj_set_width(d, w > 2 ? w : 2);
    lv_obj_set_style_bg_color(d, disc_color(v < 0 ? who ^ 1 : who), 0);
}

/**
 * @brief A disc has turned over: when the last has, the board's turn may begin.
 * @param[in] a  the animation
 */
static void flip_done_cb(lv_anim_t *a)
{
    if (s_flipping > 0) {
        s_flipping--;
    }
    if (!s_flipping) {
        rv_refresh();
        end_sound(reversi_result(&s_g));
        think();
    }
}

/**
 * @brief Shows a move just made: its disc placed, the trapped ones turning over one after another.
 * @param[in] sq  the move
 * @param[in] flipped  the discs it flipped
 */
static void show_move(int sq, uint64_t flipped)
{
    const int who = reversi_cell(&s_g, sq);
    int k = 0;
    for (int i = 0; i < REVERSI_SQUARES; i++) {
        if (!(flipped & (1ULL << i))) {
            continue;
        }
        lv_obj_t *d = s_disc[i];
        lv_obj_set_user_data(d, (void *)(intptr_t)who);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, d);
        lv_anim_set_exec_cb(&a, flip_exec_cb);
        lv_anim_set_values(&a, -DISC, DISC);
        lv_anim_set_duration(&a, FLIP_MS);
        lv_anim_set_delay(&a, 60 * k++);
        lv_anim_set_completed_cb(&a, flip_done_cb);
        s_flipping++;
        lv_anim_start(&a);
    }
    lv_obj_set_hidden(s_disc[sq], false);
    lv_obj_set_style_bg_color(s_disc[sq], disc_color(who), 0);
    lv_obj_set_width(s_disc[sq], DISC);
    rv_refresh();
    if (!s_flipping) {                      /* (never: a move always flips) */
        flip_done_cb(NULL);
    }
}

/**
 * @brief Draws the discs, the dots, the counts, the status line and Undo from the game.
 */
static void rv_refresh(void)
{
    if (!s_board) {
        return;
    }
    const int r = reversi_result(&s_g), turn = reversi_turn(&s_g);
    const bool yours = r < 0 && !s_flipping && !boards_turn();
    const uint64_t moves = yours ? reversi_moves(&s_g) : 0;
    for (int sq = 0; sq < REVERSI_SQUARES; sq++) {
        const int who = reversi_cell(&s_g, sq);
        lv_obj_t *d = s_disc[sq];
        if (!s_flipping) {                  /* (mid-flip, the animation draws the turning ones) */
            lv_obj_set_hidden(d, who < 0);
            lv_obj_set_width(d, DISC);
            if (who >= 0) {
                lv_obj_set_style_bg_color(d, disc_color(who), 0);
            }
        }
        lv_obj_set_style_border_width(d, sq == s_g.last ? 4 : 0, 0);   /* the last move: a ring */
        lv_obj_set_hidden(s_dot[sq], !(moves & (1ULL << sq)));
    }
    for (int w = 0; w < 2; w++) {
        lv_label_set_text_fmt(s_count[w], "%d", reversi_count(&s_g, w));
    }
    static const char *const NAME[2] = {"Black", "White"};
    char text[64];
    if (r == 2) {
        snprintf(text, sizeof(text), "A draw");
    } else if (r >= 0) {
        snprintf(text, sizeof(text), "%s", vs_board() ? (r == s_human ? "You win!" : "The board wins")
                 : r ? "White wins!" : "Black wins!");
    } else if (vs_board()) {
        snprintf(text, sizeof(text), "%s%s", s_g.pos.passed ? (turn == s_human ? "The board passes: " : "You pass: ") : "",
                 turn == s_human ? "your turn" : "the board is thinking ...");
        text[0] = (char)(text[0] >= 'a' && text[0] <= 'z' ? text[0] - 32 : text[0]);
    } else {
        snprintf(text, sizeof(text), "%s%s's turn", s_g.pos.passed ? (turn ? "Black passes: " : "White passes: ") : "",
                 NAME[turn]);
    }
    lv_label_set_text(s_status, text);
    bool can_undo = false;
    for (int i = 0; i < s_g.moves; i++) {   /* against the board: a move of yours to go back to */
        can_undo |= !vs_board() || s_g.hist[i].turn == s_human;
    }
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !can_undo || s_flipping);
}

/**
 * @brief Picks up the board's move when it's ready (and THINK_MS has gone by), and starts the search when due.
 * @param[in] t  the timer
 */
static void rv_poll(lv_timer_t *t)
{
    if (s_done && !s_flipping && (esp_timer_get_time() - s_asked_us) / 1000 >= THINK_MS) {
        s_done = false;
        if (s_job_gen == s_gen && boards_turn()) {
            const uint64_t f = reversi_play(&s_g, s_ai_sq);
            if (f) {
                sfx_play(SFX_TOUCH);
                show_move(s_ai_sq, f);
            }
        }
    }
    think();
}

/**
 * @brief A square tapped: your disc played there, if it's a move.
 * @param[in] e  the event (user data: the square)
 */
static void rv_square_cb(lv_event_t *e)
{
    const int sq = (int)(intptr_t)lv_event_get_user_data(e);
    if (s_flipping || boards_turn()) {
        return;
    }
    const uint64_t f = reversi_play(&s_g, sq);
    if (f) {
        show_move(sq, f);
    }
}

/**
 * @brief Undo: the last move taken back (against the board: back to your last turn).
 * @param[in] e  the event
 */
static void rv_undo_tap_cb(lv_event_t *e)
{
    if (s_flipping) {
        return;
    }
    if (vs_board()) {
        bool any = false;
        for (int i = 0; i < s_g.moves; i++) {
            any |= s_g.hist[i].turn == s_human;
        }
        if (!any) {
            return;
        }
        do {
            reversi_undo(&s_g);
        } while (s_g.moves && reversi_turn(&s_g) != s_human);
    } else {
        reversi_undo(&s_g);
    }
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    rv_refresh();
    think();
}

/**
 * @brief New game: against the board, the colours swap.
 * @param[in] e  the event
 */
static void rv_new_tap_cb(lv_event_t *e)
{
    if (s_flipping) {
        return;
    }
    if (vs_board()) {
        s_human ^= 1;
    }
    new_game();
    rv_refresh();
    think();
}

/**
 * @brief An opponent tab: a new game against it, you black.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void rv_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 3 || (int)sel == s_mode) {
        return;
    }
    if (s_flipping) {                       /* (after the discs turn: the tab put back) */
        lv_buttonmatrix_set_button_ctrl(s_tabs, (uint32_t)s_mode, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    s_mode = (int)sel;
    s_human = 0;
    new_game();
    rv_refresh();
    think();
}

/**
 * @brief A disc and its count, for the status row.
 * @param[in] row  the row
 * @param[in] who  0 black, 1 white
 */
static void count_item(lv_obj_t *row, int who)
{
    lv_obj_t *d = lv_obj_create(row);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 24, 24);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, disc_color(who), 0);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C_MUTED, 0);
    s_count[who] = make_label(row, &lv_font_montserrat_22, C_TEXT);
    lv_obj_set_style_min_width(s_count[who], 34, 0);
}

/* (documented in ui_reversi.h) */
void reversi_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    s_flipping = 0;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Reversi");
    lv_obj_set_pos(t, 150, 20);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, rv_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, rv_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, rv_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the counts and the status, centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 10, 0);
    count_item(row, 0);
    count_item(row, 1);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);
    lv_obj_set_style_margin_left(s_status, 12, 0);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD, BOARD);
    lv_obj_set_pos(s_board, (SCR_W - BOARD) / 2, BOARD_Y);
    lv_obj_set_style_radius(s_board, 12, 0);
    lv_obj_set_style_bg_opa(s_board, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_board, lv_color_hex(FELT_DK), 0);
    lv_obj_set_scrollable(s_board, false);
    for (int sq = 0; sq < REVERSI_SQUARES; sq++) {
        const int r = sq / REVERSI_N, c = sq % REVERSI_N;
        lv_obj_t *cell = lv_obj_create(s_board);    /* the square: tapped to play */
        lv_obj_remove_style_all(cell);
        lv_obj_set_size(cell, CELL - 2, CELL - 2);
        lv_obj_set_pos(cell, PAD + c * CELL + 1, PAD + r * CELL + 1);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(cell, lv_color_hex(FELT), 0);
        lv_obj_set_scrollable(cell, false);
        lv_obj_set_clickable(cell, true);
        lv_obj_add_event_cb(cell, rv_square_cb, LV_EVENT_CLICKED, (void *)(intptr_t)sq);
        lv_obj_t *dot = lv_obj_create(cell);
        s_dot[sq] = dot;
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 16, 16);
        lv_obj_center(dot);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_40, 0);
        lv_obj_set_style_bg_color(dot, lv_color_black(), 0);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *d = lv_obj_create(cell);
        s_disc[sq] = d;
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, DISC, DISC);
        lv_obj_align(d, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(d, lv_color_hex(0xE53935), 0);   /* (the last move: a red ring) */
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }

    s_timer = lv_timer_create(rv_poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    rv_refresh();
}

/* (documented in ui_reversi.h) */
void reversi_ui_set_shown(bool shown)
{
    if (!s_timer) {
        return;
    }
    if (shown) {
        rv_refresh();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

/* (documented in ui_reversi.h) */
bool is_reversi_in_progress(void)
{
    return s_started && s_g.moves > 0 && reversi_result(&s_g) < 0;
}

/* (documented in ui_reversi.h) */
void reversi_ui_dump(games_dump_fn out)
{
    static const char *const WHO[] = {"black", "white", "draw"};
    const int r = reversi_result(&s_g);
    const bool busy = s_flipping > 0 || s_busy || boards_turn();
    out("MINI reversi mode=%s you=%s turn=%s result=%s black=%d white=%d last=%d busy=%d\n", games_mode_name(s_mode),
        s_mode ? WHO[s_human] : "both", WHO[reversi_turn(&s_g)], r < 0 ? "going" : WHO[r], reversi_count(&s_g, 0),
        reversi_count(&s_g, 1), s_g.last, busy);
    const uint64_t legal = r < 0 ? reversi_moves(&s_g) : 0;
    for (int row = 0; row < REVERSI_N; row++) {
        char line[REVERSI_N + 1];
        for (int c = 0; c < REVERSI_N; c++) {
            const int sq = row * REVERSI_N + c, who = reversi_cell(&s_g, sq);
            line[c] = who == 0 ? 'b' : who == 1 ? 'w' : (legal >> sq) & 1 ? '+' : '.';
        }
        line[REVERSI_N] = 0;
        out("ROW %s\n", line);
    }
    games_dump_tap(out, s_disc[0], s_disc[1], s_disc[REVERSI_N]);
}
