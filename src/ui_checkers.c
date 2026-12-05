/**
 * @file ui_checkers.c
 * @ingroup ui_checkers
 * @brief The Checkers screen: the board, a piece picked and moved (sliding, hop by hop, over the pieces it
 *        takes), the opponent tabs, Undo and New game; the board's own moves searched in a task on core 0.
 */
#include "ui_checkers.h"
#include "ui_internal.h"
#include "checkers_core.h"
#include <stdlib.h>
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void ck_square_cb(lv_event_t *e);
static void ck_undo_tap_cb(lv_event_t *e);
static void ck_new_tap_cb(lv_event_t *e);
static void ck_mode_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);
static void hop(int i);

#define CELL     68                     /**< a square's side, px */
#define BOARD    (8 * CELL)             /**< the board's side */
#define BOARD_Y  166                    /**< its top */
#define PIECE    54                     /**< a piece's diameter */
#define CROWN    28                     /**< a king's ring's */
#define DOT      20                     /**< a square it can move to: a dot this big */
#define POLL_MS  40                     /**< the board's move looked for */
#define THINK_MS 450                    /**< the board's move shown no sooner than this after yours */
#define HOP_MS   220                    /**< a piece's slide, a square (a jump: two) */
#define LIGHT    0xE9D3A8               /**< the light squares */
#define DARK     0x8A5A36               /**< the dark ones */
#define DARK_MOVED 0xA8743F             /**< the last move's squares */
#define RED      0xC62828               /**< red's pieces */
#define RED_RIM  0x7F1616
#define WHITE    0xF4F0E6               /**< white's */
#define WHITE_RIM 0xA59D8C
#define GOLD     0xE5B53A               /**< a king's ring */

/** the opponent tabs: mode 0 is two players, 1..3 the board at CHECKERS_EASY..CHECKERS_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static checkers_t *s_g;                 /**< the game (malloc: ~7 KB, with Undo's positions) */
static bool s_started;                  /**< s_g is set up (the first look) */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static int s_first;                     /**< who began this game: 0 red, 1 white (alternates) */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its move is ready (s_ai_move) */
static checkers_move_t s_ai_move;       /**< the move it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static checkers_pos_t s_job;            /**< the position it searches */
static checkers_level_t s_job_level;    /**< at what strength */
static int64_t s_asked_us;              /**< when it was asked (THINK_MS) */
static volatile int s_think_ms = -1;    /**< the last search's time, ms (-1: none yet; devctl mini) */

/* the screen */
static lv_obj_t *s_board;               /**< the board */
static lv_obj_t *s_sq[CHECKERS_SQ];     /**< the dark squares (tapped) */
static lv_obj_t *s_pc[CHECKERS_SQ];     /**< the piece on each */
static lv_obj_t *s_crown[CHECKERS_SQ];  /**< its king's ring */
static lv_obj_t *s_dot[CHECKERS_SQ];    /**< "it can go here" */
static lv_obj_t *s_mover;               /**< the piece sliding (hidden between moves) */
static lv_obj_t *s_mover_crown;         /**< its king's ring */
static lv_obj_t *s_status;              /**< "Your turn", "Red wins!" ... */
static lv_obj_t *s_status_disc;         /**< the colour to move (or that won) */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */

/* a move being shown */
static bool s_moving;                   /**< a piece is sliding: taps wait */
static checkers_move_t s_anim;          /**< the move */
static uint32_t s_gone;                 /**< the squares whose pieces are hidden (the mover's, those jumped so far) */
static int s_sel = -1;                  /**< the square picked (-1: none) */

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
    return vs_board() && checkers_result(&s_g->pos) < 0 && s_g->pos.turn == 1;
}

/**
 * @brief A square's top left corner on the board.
 * @param[in] sq  the square
 * @param[out] x  ...
 * @param[out] y  ...
 */
static void square_xy(int sq, int *x, int *y)
{
    int col, row;
    checkers_xy(sq, &col, &row);
    *x = col * CELL;
    *y = (7 - row) * CELL;
}

/**
 * @brief A piece's look: its side's colours, a gold ring for a king.
 * @param[in] pc  the piece
 * @param[in] crown  its ring
 * @param[in] what  checkers_at(): 1 red man, 2 red king, 3 white man, 4 white king
 */
static void piece_look(lv_obj_t *pc, lv_obj_t *crown, int what)
{
    const bool white = what >= 3;
    lv_obj_set_style_bg_color(pc, lv_color_hex(white ? WHITE : RED), 0);
    lv_obj_set_style_border_color(pc, lv_color_hex(white ? WHITE_RIM : RED_RIM), 0);
    lv_obj_set_hidden(crown, what != 2 && what != 4);
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the move in s_ai_move.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    checkers_move_t m;
    checkers_best_move(&s_job, s_job_level, esp_random(), &m, &nodes);
    s_think_ms = (int)((esp_timer_get_time() - t0) / 1000);
    printf("checkers: %s move, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], (unsigned)nodes,
           s_think_ms, (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_ai_move = m;
    s_done = true;
    s_busy = false;
    vTaskDelete(NULL);
}

/**
 * @brief Starts the board's search, if it's its turn and none is running.
 */
static void think(void)
{
    if (!boards_turn() || s_busy || s_moving || (s_done && s_job_gen == s_gen)) {
        return;
    }
    s_job = s_g->pos;
    s_job_level = (checkers_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    s_asked_us = esp_timer_get_time();
    if (xTaskCreatePinnedToCore(think_task, "checkers", 8192, NULL, 2, NULL, 0) != pdPASS) {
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
    checkers_init(s_g, s_first);
    s_gen++;
    s_done = false;
    s_sel = -1;
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  checkers_result()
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
 * @brief The mover's place.
 * @param[in] obj  the mover
 * @param[in] v  0..1024 along the hop
 */
static void hop_cb(void *obj, int32_t v)
{
    (void)obj;
    const int i = (int)(intptr_t)lv_obj_get_user_data(s_mover) - 1;   /* (the hop: hop() set it) */
    const int from = i ? s_anim.path[i - 1] : s_anim.from, to = s_anim.path[i];
    int x1, y1, x2, y2;
    square_xy(from, &x1, &y1);
    square_xy(to, &x2, &y2);
    const int off = (CELL - PIECE) / 2;
    lv_obj_set_pos(s_mover, x1 + (x2 - x1) * v / 1024 + off, y1 + (y2 - y1) * v / 1024 + off);
}

/**
 * @brief A hop done: the piece jumped over (if any) taken off, then the next hop or the move's end.
 * @param[in] a  the animation
 */
static void hop_done_cb(lv_anim_t *a)
{
    const int i = (int)(intptr_t)lv_obj_get_user_data(s_mover) - 1;
    const int from = i ? s_anim.path[i - 1] : s_anim.from, to = s_anim.path[i];
    int x1, y1, x2, y2;
    checkers_xy(from, &x1, &y1);
    checkers_xy(to, &x2, &y2);
    if (abs(x2 - x1) == 2) {                /* a jump: the piece between goes */
        const int mid = checkers_sq((x1 + x2) / 2, (y1 + y2) / 2);
        s_gone |= 1u << mid;
        lv_obj_set_hidden(s_pc[mid], true);
        sfx_play(SFX_UNIT_DONE);
    }
    if (i + 1 < s_anim.n) {
        hop(i + 1);
        return;
    }
    checkers_play(s_g, &s_anim);
    s_moving = false;
    s_gone = 0;
    lv_obj_set_hidden(s_mover, true);
    refresh();
    end_sound(checkers_result(&s_g->pos));
    think();
}

/**
 * @brief Slides the mover on one hop of s_anim.
 * @param[in] i  which (0: from its square to the first landing)
 */
static void hop(int i)
{
    lv_obj_set_user_data(s_mover, (void *)(intptr_t)(i + 1));
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_mover);
    lv_anim_set_exec_cb(&a, hop_cb);
    lv_anim_set_values(&a, 0, 1024);
    lv_anim_set_duration(&a, s_anim.caps ? HOP_MS + 60 : HOP_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_completed_cb(&a, hop_done_cb);
    lv_anim_start(&a);
}

/**
 * @brief Shows a move: the piece lifted from its square and slid along its path (the game changes at its end).
 * @param[in] m  the move
 */
static void start_move(const checkers_move_t *m)
{
    s_anim = *m;
    s_moving = true;
    s_sel = -1;
    s_gone = 1u << m->from;
    piece_look(s_mover, s_mover_crown, checkers_at(&s_g->pos, m->from));
    lv_obj_set_hidden(s_mover, false);
    lv_obj_move_foreground(s_mover);
    sfx_play(SFX_TOUCH);
    refresh();
    hop(0);
}

/**
 * @brief The moves of the side to move (when a person moves it).
 * @param[out] m  gets them
 * @return how many (0: the board's turn, or the game over)
 */
static int my_moves(checkers_move_t *m)
{
    if (!s_g || s_moving || boards_turn() || checkers_result(&s_g->pos) >= 0) {
        return 0;
    }
    return checkers_moves(&s_g->pos, m);
}

/**
 * @brief Draws the pieces, the picked piece and where it can go, the last move, the status line and Undo.
 */
static void refresh(void)
{
    if (!s_board) {
        return;
    }
    checkers_move_t m[CHECKERS_MAX_MOVES];
    const int n = my_moves(m);
    uint32_t dest = 0;
    for (int i = 0; i < n; i++) {
        if (m[i].from == s_sel) {
            dest |= 1u << m[i].path[m[i].n - 1];
        }
    }
    const checkers_move_t *last = &s_g->last;
    uint32_t moved = 0;
    if (last->n && !s_moving) {
        moved = 1u << last->from | 1u << last->path[last->n - 1];
    }
    for (int sq = 0; sq < CHECKERS_SQ; sq++) {
        const int what = checkers_at(&s_g->pos, sq);
        lv_obj_set_hidden(s_pc[sq], !what || (s_gone >> sq & 1));
        if (what) {
            piece_look(s_pc[sq], s_crown[sq], what);
        }
        lv_obj_set_style_bg_color(s_sq[sq], lv_color_hex(moved >> sq & 1 ? DARK_MOVED : DARK), 0);
        lv_obj_set_style_border_width(s_sq[sq], sq == s_sel ? 4 : 0, 0);
        lv_obj_set_hidden(s_dot[sq], !(dest >> sq & 1));
    }
    const int r = checkers_result(&s_g->pos);
    int who = s_g->pos.turn;
    const bool must = n && m[0].caps;
    const char *text;
    if (r < 0 || s_moving) {
        if (vs_board()) {
            text = who ? "The board is thinking ..." : must ? "Your turn: you must jump" : "Your turn";
        } else {
            text = who ? (must ? "White's turn: a jump is a must" : "White's turn")
                   : (must ? "Red's turn: a jump is a must" : "Red's turn");
        }
    } else if (r == 2) {
        text = "A draw: 40 moves each without a capture";
    } else {
        who = r;
        text = vs_board() ? (r == 0 ? "You win!" : "The board wins") : (r ? "White wins!" : "Red wins!");
    }
    lv_label_set_text(s_status, text);
    lv_obj_set_style_bg_color(s_status_disc, lv_color_hex(who ? WHITE : RED), 0);
    lv_obj_set_style_border_color(s_status_disc, lv_color_hex(who ? WHITE_RIM : RED_RIM), 0);
    lv_obj_set_hidden(s_status_disc, r == 2 && !s_moving);
    const bool can_undo = vs_board() ? s_g->moves > (s_first == 1 ? 1 : 0) : s_g->moves > 0;
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !can_undo || s_moving);
}

/**
 * @brief Picks up the board's move when it's ready (and THINK_MS has gone by), and starts the search when due.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    if (s_done && !s_moving && (esp_timer_get_time() - s_asked_us) / 1000 >= THINK_MS) {
        s_done = false;
        if (s_job_gen == s_gen && boards_turn()) {
            start_move(&s_ai_move);
        }
    }
    think();
}

/**
 * @brief A dark square tapped: a piece of the side to move picked (or another), or the picked one moved here.
 * @param[in] e  the event (user data: the square)
 */
static void ck_square_cb(lv_event_t *e)
{
    const int sq = (int)(intptr_t)lv_event_get_user_data(e);
    checkers_move_t m[CHECKERS_MAX_MOVES];
    const int n = my_moves(m);
    if (!n) {
        return;
    }
    if (s_sel >= 0) {                       /* here: the move (of those ending here, the one taking most) */
        int best = -1;
        for (int i = 0; i < n; i++) {
            if (m[i].from == s_sel && m[i].path[m[i].n - 1] == sq &&
                    (best < 0 || __builtin_popcount(m[i].caps) > __builtin_popcount(m[best].caps))) {
                best = i;
            }
        }
        if (best >= 0) {
            start_move(&m[best]);
            return;
        }
    }
    int pick = -1;
    for (int i = 0; i < n; i++) {
        if (m[i].from == sq) {
            pick = sq;
        }
    }
    if (pick < 0 && checkers_at(&s_g->pos, sq) && (checkers_at(&s_g->pos, sq) >= 3) == s_g->pos.turn) {
        sfx_play(SFX_ERROR);                /* (yours, but it can't move: another must jump, or it's stuck) */
    }
    s_sel = pick == s_sel ? -1 : pick;
    refresh();
}

/**
 * @brief Undo: the last move taken back (against the board: its reply too, back to your turn).
 * @param[in] e  the event
 */
static void ck_undo_tap_cb(lv_event_t *e)
{
    if (s_moving) {
        return;
    }
    if (vs_board()) {
        if (s_g->moves <= (s_first == 1 ? 1 : 0)) {
            return;
        }
        do {
            checkers_undo(s_g);
        } while (s_g->moves && s_g->pos.turn != 0);
    } else {
        checkers_undo(s_g);
    }
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    s_sel = -1;
    refresh();
    think();
}

/**
 * @brief New game: the other colour begins.
 * @param[in] e  the event
 */
static void ck_new_tap_cb(lv_event_t *e)
{
    if (s_moving) {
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
static void ck_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 3 || (int)sel == s_mode) {
        return;
    }
    if (s_moving) {                         /* (after the move: the tab put back) */
        lv_buttonmatrix_set_button_ctrl(s_tabs, (uint32_t)s_mode, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    s_mode = (int)sel;
    s_started = false;                      /* (red begins against a new opponent) */
    new_game();
    refresh();
    think();
}

/**
 * @brief A round piece (a man; a king shows its gold ring).
 * @param[in] parent  where
 * @param[out] crown  gets its ring
 * @return the piece
 */
static lv_obj_t *make_piece(lv_obj_t *parent, lv_obj_t **crown)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, PIECE, PIECE);
    lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(p, 4, 0);
    lv_obj_set_style_shadow_width(p, 8, 0);
    lv_obj_set_style_shadow_offset_y(p, 3, 0);
    lv_obj_set_style_shadow_opa(p, LV_OPA_40, 0);
    lv_obj_remove_flag(p, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scrollable(p, false);
    lv_obj_t *c = lv_obj_create(p);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, CROWN, CROWN);
    lv_obj_center(c);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(c, 5, 0);
    lv_obj_set_style_border_color(c, lv_color_hex(GOLD), 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
    *crown = c;
    return p;
}

/* (documented in ui_checkers.h) */
void checkers_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_g) {
        s_g = malloc(sizeof(*s_g));
        s_started = false;
    }
    if (!s_started) {
        new_game();
    }
    s_moving = false;
    s_gone = 0;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Checkers");
    lv_obj_set_pos(t, 150, 20);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, ck_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, ck_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, ck_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the status: a piece and a line, centred */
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
    lv_obj_set_style_border_width(s_status_disc, 3, 0);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD, BOARD);
    lv_obj_set_pos(s_board, (SCR_W - BOARD) / 2, BOARD_Y);
    lv_obj_set_style_bg_opa(s_board, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_board, lv_color_hex(LIGHT), 0);
    lv_obj_set_style_outline_width(s_board, 4, 0);
    lv_obj_set_style_outline_color(s_board, lv_color_hex(0x5A3A22), 0);
    lv_obj_set_scrollable(s_board, false);
    for (int sq = 0; sq < CHECKERS_SQ; sq++) {
        int x, y;
        square_xy(sq, &x, &y);
        lv_obj_t *s = lv_obj_create(s_board);
        s_sq[sq] = s;
        lv_obj_remove_style_all(s);
        lv_obj_set_size(s, CELL, CELL);
        lv_obj_set_pos(s, x, y);
        lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(s, C_ACCENT, 0);  /* (the piece picked: a frame) */
        lv_obj_set_scrollable(s, false);
        lv_obj_set_clickable(s, true);
        lv_obj_add_event_cb(s, ck_square_cb, LV_EVENT_CLICKED, (void *)(intptr_t)sq);
        s_pc[sq] = make_piece(s, &s_crown[sq]);
        lv_obj_center(s_pc[sq]);
        lv_obj_t *d = lv_obj_create(s);
        s_dot[sq] = d;
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, DOT, DOT);
        lv_obj_center(d);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(d, C_ACCENT, 0);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
    s_mover = make_piece(s_board, &s_mover_crown);
    lv_obj_set_hidden(s_mover, true);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_checkers.h) */
void checkers_ui_set_shown(bool shown)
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

/* (documented in ui_checkers.h) */
bool is_checkers_in_progress(void)
{
    return s_started && s_g && s_g->moves > 0 && checkers_result(&s_g->pos) < 0;
}

/* (documented in ui_checkers.h) */
void checkers_ui_dump(games_dump_fn out)
{
    static const char *const WHO[] = {"red", "white", "draw"};
    static const char PIECE_CH[] = ".rRwW";
    if (!s_g) {
        return;
    }
    checkers_move_t m[CHECKERS_MAX_MOVES];
    const int n = my_moves(m);
    const int r = checkers_result(&s_g->pos);
    out("MINI checkers mode=%s turn=%s result=%s moves=%d busy=%d must=%d sel=%d think=%d\n",
        games_mode_name(s_mode), WHO[s_g->pos.turn], r < 0 ? "going" : WHO[r], s_g->moves,
        s_moving || s_busy || boards_turn(), n && m[0].caps, s_sel, s_think_ms);
    for (int y = 7; y >= 0; y--) {
        char line[9];
        for (int x = 0; x < 8; x++) {
            const int sq = checkers_sq(x, y);
            line[x] = sq < 0 ? '.' : PIECE_CH[checkers_at(&s_g->pos, sq)];
        }
        line[8] = 0;
        out("ROW %s\n", line);
    }
    lv_area_t a;
    lv_obj_get_coords(s_board, &a);
    out("TAP %d %d %d %d\n", a.x1 + CELL / 2, a.y1 + CELL / 2, CELL, CELL);
}
