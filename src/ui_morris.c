/**
 * @file ui_morris.c
 * @ingroup ui_morris
 * @brief The Nine Men's Morris screen: the board and the hands, a piece placed or moved (sliding), a mill's
 *        take, the opponent tabs, Undo and New game; the board's own moves searched in a task on core 0.
 */
#include "ui_morris.h"
#include "ui_internal.h"
#include "morris_core.h"
#include <stdlib.h>
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* this file's own functions, in any order */
static void mm_point_cb(lv_event_t *e);
static void mm_undo_tap_cb(lv_event_t *e);
static void mm_new_tap_cb(lv_event_t *e);
static void mm_mode_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);
static void take_anim(void);

#define STEP     84                     /**< the grid's step, px (the points sit on a 7 x 7 grid) */
#define MARGIN   28                     /**< the grid's first place from the board's edge */
#define BOARD    (2 * MARGIN + 6 * STEP)  /**< the board's side */
#define BOARD_X  ((SCR_W - BOARD) / 2)  /**< its left */
#define BOARD_Y  158                    /**< its top */
#define LINE     6                      /**< a line's width */
#define SPOT     64                     /**< a point's tap area */
#define PIECE    52                     /**< a piece's diameter */
#define HAND_PC  30                     /**< a piece in hand's */
#define HAND_DY  36                     /**< the hand's step down */
#define HAND_Y   214                    /**< the hand's top piece's top */
#define DOT      20                     /**< a point it can go to: a dot this big */
#define POLL_MS  40                     /**< the board's move looked for */
#define THINK_MS 450                    /**< the board's move shown no sooner than this after yours */
#define SLIDE_MS 260                    /**< a piece's slide */
#define TAKE_MS  240                    /**< a taken piece shrinking away */
#define WOOD     0xE9D3A8               /**< the board */
#define INK      0x5A3A22               /**< its lines */
#define WHITE    0xF4F0E6               /**< white's pieces */
#define WHITE_RIM 0xA59D8C
#define BLACK    0x2B2B2B               /**< black's */
#define BLACK_RIM 0x5C5C5C
#define TAKE_RING 0xE0522D              /**< a piece a mill can take */

/** the opponent tabs: mode 0 is two players, 1..3 the board at MORRIS_EASY..MORRIS_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static morris_t *s_g;                   /**< the game (malloc: ~5 KB, with Undo's positions) */
static bool s_started;                  /**< s_g is set up (the first look) */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static int s_first;                     /**< who began this game: 0 white, 1 black (alternates) */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its move is ready (s_ai_move) */
static morris_move_t s_ai_move;         /**< the move it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static morris_pos_t s_job;              /**< the position it searches */
static morris_level_t s_job_level;      /**< at what strength */
static int64_t s_asked_us;              /**< when it was asked (THINK_MS) */
static volatile int s_think_ms = -1;    /**< the last search's time, ms (-1: none yet; devctl mini) */

/* the screen */
static lv_obj_t *s_board;               /**< the board */
static lv_obj_t *s_spot[MORRIS_POINTS]; /**< each point's tap area */
static lv_obj_t *s_pc[MORRIS_POINTS];   /**< the piece on each */
static lv_obj_t *s_dot[MORRIS_POINTS];  /**< "it can go here" */
static lv_obj_t *s_hand[2][MORRIS_PIECES];  /**< each side's pieces in hand (white's left, black's right) */
static lv_obj_t *s_mover;               /**< the piece sliding (hidden between moves) */
static lv_obj_t *s_status;              /**< "Your turn", "White wins!" ... */
static lv_obj_t *s_status_disc;         /**< the colour to move (or that won) */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */

/* a move being made or shown */
static int s_sel = -1;                  /**< the piece picked (-1: none) */
static bool s_taking;                   /**< a mill made: a piece to take is being picked */
static int s_pend_from, s_pend_to;      /**< the move waiting for its take (from -1: placed) */
static bool s_moving;                   /**< a piece is sliding or a taken one shrinking: taps wait */
static morris_move_t s_anim;            /**< the move */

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
    return vs_board() && morris_result(&s_g->pos) < 0 && s_g->pos.turn == 1;
}

/**
 * @brief A point's centre on the screen.
 * @param[in] pt  the point
 * @param[out] x  ...
 * @param[out] y  ...
 */
static void point_xy(int pt, int *x, int *y)
{
    int gx, gy;
    morris_xy(pt, &gx, &gy);
    *x = BOARD_X + MARGIN + gx * STEP;
    *y = BOARD_Y + MARGIN + gy * STEP;
}

/**
 * @brief A hand's piece's centre on the screen.
 * @param[in] side  0 white (left), 1 black (right)
 * @param[in] i  which, 0 the top
 * @param[out] x  ...
 * @param[out] y  ...
 */
static void hand_xy(int side, int i, int *x, int *y)
{
    *x = side ? BOARD_X + BOARD + (SCR_W - BOARD_X - BOARD) / 2 : BOARD_X / 2;
    *y = HAND_Y + HAND_PC / 2 + i * HAND_DY;
}

/**
 * @brief A piece's look: its side's colours.
 * @param[in] pc  the piece
 * @param[in] side  0 white, 1 black
 */
static void piece_look(lv_obj_t *pc, int side)
{
    lv_obj_set_style_bg_color(pc, lv_color_hex(side ? BLACK : WHITE), 0);
    lv_obj_set_style_border_color(pc, lv_color_hex(side ? BLACK_RIM : WHITE_RIM), 0);
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the move in s_ai_move.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    morris_move_t m;
    morris_best_move(&s_job, s_job_level, esp_random(), &m, &nodes);
    s_think_ms = (int)((esp_timer_get_time() - t0) / 1000);
    printf("morris: %s move, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], (unsigned)nodes,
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
    s_job_level = (morris_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    s_asked_us = esp_timer_get_time();
    if (xTaskCreatePinnedToCore(think_task, "morris", 8192, NULL, 2, NULL, 0) != pdPASS) {
        s_busy = false;                     /* (tried again at the next poll) */
    }
}

/**
 * @brief Nothing picked, no take waiting.
 */
static void unpick(void)
{
    s_sel = -1;
    s_taking = false;
}

/**
 * @brief A new game, the other colour beginning (white the first time).
 */
static void new_game(void)
{
    s_first = s_started ? s_first ^ 1 : 0;
    s_started = true;
    morris_init(s_g, s_first);
    s_gen++;
    s_done = false;
    unpick();
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  morris_result()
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
 * @brief The move made: played, the board drawn, the board's search started.
 */
static void commit(void)
{
    morris_play(s_g, &s_anim);
    s_moving = false;
    unpick();
    lv_obj_set_hidden(s_mover, true);
    refresh();
    end_sound(morris_result(&s_g->pos));
    think();
}

/**
 * @brief The mover's place along its slide.
 * @param[in] obj  the mover
 * @param[in] v  0..1024
 */
static void slide_cb(void *obj, int32_t v)
{
    int x1, y1, x2, y2;
    if (s_anim.from < 0) {
        hand_xy(s_g->pos.turn, MORRIS_PIECES - s_g->pos.hand[s_g->pos.turn], &x1, &y1);
    } else {
        point_xy(s_anim.from, &x1, &y1);
    }
    point_xy(s_anim.to, &x2, &y2);
    const int size = HAND_PC + (PIECE - HAND_PC) * (s_anim.from < 0 ? v : 1024) / 1024;
    lv_obj_set_size(obj, size, size);
    lv_obj_set_pos(obj, x1 + (x2 - x1) * v / 1024 - size / 2, y1 + (y2 - y1) * v / 1024 - size / 2);
}

/**
 * @brief The slide done: on to the take, if the move makes a mill.
 * @param[in] a  the animation
 */
static void slide_done_cb(lv_anim_t *a)
{
    (void)a;
    if (s_anim.take >= 0) {
        sfx_play(SFX_UNIT_DONE);
        take_anim();
    } else {
        commit();
    }
}

/**
 * @brief The taken piece's size.
 * @param[in] obj  the piece
 * @param[in] v  its size
 */
static void shrink_cb(void *obj, int32_t v)
{
    lv_obj_set_size(obj, v, v);
    lv_obj_center(obj);
}

/**
 * @brief The taken piece gone: the move made.
 * @param[in] a  the animation
 */
static void shrink_done_cb(lv_anim_t *a)
{
    lv_obj_t *pc = a->var;
    lv_obj_set_size(pc, PIECE, PIECE);
    lv_obj_center(pc);
    commit();
}

/**
 * @brief The taken piece shrinks away.
 */
static void take_anim(void)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_pc[s_anim.take]);
    lv_anim_set_exec_cb(&a, shrink_cb);
    lv_anim_set_values(&a, PIECE, 0);
    lv_anim_set_duration(&a, TAKE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_completed_cb(&a, shrink_done_cb);
    lv_anim_start(&a);
}

/**
 * @brief Shows a move: the piece slid from its hand or point (the game changes at its end), then the take.
 * @param[in] m  the move
 * @param[in] is_placed  the piece is already shown where it goes (a take picked after it): only the take
 */
static void start_move(const morris_move_t *m, bool is_placed)
{
    s_anim = *m;
    s_moving = true;
    s_sel = -1;
    s_taking = false;
    if (is_placed) {
        s_pend_from = m->from;              /* (refresh() keeps the piece shown where it went) */
        s_pend_to = m->to;
        refresh();
        sfx_play(SFX_UNIT_DONE);
        take_anim();
        return;
    }
    piece_look(s_mover, s_g->pos.turn);
    lv_obj_set_hidden(s_mover, false);
    lv_obj_move_foreground(s_mover);
    sfx_play(SFX_TOUCH);
    refresh();
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_mover);
    lv_anim_set_exec_cb(&a, slide_cb);
    lv_anim_set_values(&a, 0, 1024);
    lv_anim_set_duration(&a, m->from >= 0 && !is_morris_adjacent(m->from, m->to) ? SLIDE_MS + 120 : SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_completed_cb(&a, slide_done_cb);
    lv_anim_start(&a);
}

/**
 * @brief The moves of the side to move (when a person moves it).
 * @param[out] m  gets them
 * @return how many (0: the board's turn, or the game over)
 */
static int my_moves(morris_move_t *m)
{
    if (!s_g || s_moving || boards_turn() || morris_result(&s_g->pos) >= 0) {
        return 0;
    }
    return morris_moves(&s_g->pos, m);
}

/**
 * @brief The position as drawn: a move under way or waiting for its take shown made (its take not yet).
 * @param[out] p  gets it
 */
static void shown_pos(morris_pos_t *p)
{
    *p = s_g->pos;
    const bool pending = s_taking || (s_moving && s_anim.take >= 0 && s_pend_to == s_anim.to);
    int from = s_pend_from, to = s_pend_to;
    if (s_moving && !pending) {
        from = s_anim.from;                 /* (sliding: neither end shows it, the mover does) */
        to = -1;
    } else if (!pending) {
        return;
    }
    const int t = p->turn;
    if (from < 0) {
        p->hand[t]--;
    } else {
        p->men[t] &= ~(1u << from);
    }
    if (to >= 0) {
        p->men[t] |= 1u << to;
    }
}

/**
 * @brief Draws the pieces and the hands, the picked piece and where it can go, the pieces a mill can take, the
 *        last move, the status line and Undo.
 */
static void refresh(void)
{
    if (!s_board) {
        return;
    }
    morris_move_t m[MORRIS_MAX_MOVES];
    const int n = my_moves(m);
    uint32_t dest = 0, takes = 0;
    for (int i = 0; i < n; i++) {
        if (s_taking && m[i].from == s_pend_from && m[i].to == s_pend_to && m[i].take >= 0) {
            takes |= 1u << m[i].take;
        } else if (!s_taking && s_sel >= 0 && m[i].from == s_sel) {
            dest |= 1u << m[i].to;
        }
    }
    morris_pos_t p;
    shown_pos(&p);
    const int t = s_g->pos.turn;
    for (int pt = 0; pt < MORRIS_POINTS; pt++) {
        const int what = morris_at(&p, pt);
        lv_obj_set_hidden(s_pc[pt], !what);
        if (what) {
            piece_look(s_pc[pt], what - 1);
        }
        lv_obj_set_style_outline_width(s_pc[pt], takes >> pt & 1 ? 4 : 0, 0);
        lv_obj_set_style_border_width(s_spot[pt], pt == s_sel ? 4 : 0, 0);
        const bool last = !s_moving && !s_taking && s_g->last.to >= 0 && (pt == s_g->last.to || pt == s_g->last.from);
        lv_obj_set_style_bg_opa(s_spot[pt], last ? LV_OPA_30 : LV_OPA_TRANSP, 0);
        lv_obj_set_hidden(s_dot[pt], !(dest >> pt & 1));
    }
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < MORRIS_PIECES; i++) {
            lv_obj_set_hidden(s_hand[side][i], i < MORRIS_PIECES - p.hand[side]);  /* (taken from the top) */
        }
    }
    const int r = morris_result(&s_g->pos);
    int who = t;
    static char text[80];
    const char *name = t ? "Black" : "White", *other = t ? "white" : "black";
    const int phase = morris_phase(&s_g->pos, t);
    if (r < 0 || s_moving) {
        if (vs_board() && t == 1) {
            snprintf(text, sizeof(text), "The board is thinking ...");
        } else if (s_taking) {
            snprintf(text, sizeof(text), vs_board() ? "A mill! Take one of its pieces" : "%s's mill: take a %s piece",
                     name, other);
        } else if (vs_board()) {
            snprintf(text, sizeof(text), phase == 0 ? "Your turn: place a piece (%d in hand)"
                     : phase == 1 ? "Your turn: move a piece" : "Your turn: three left, fly anywhere",
                     s_g->pos.hand[0]);
        } else if (phase == 0) {
            snprintf(text, sizeof(text), "%s to place (%d in hand)", name, s_g->pos.hand[t]);
        } else {
            snprintf(text, sizeof(text), phase == 1 ? "%s to move" : "%s: three left, fly anywhere", name);
        }
    } else if (r == 2) {
        snprintf(text, sizeof(text), "A draw: 50 moves each without a mill");
    } else {
        who = r;
        snprintf(text, sizeof(text), "%s", vs_board() ? (r == 0 ? "You win!" : "The board wins")
                 : (r ? "Black wins!" : "White wins!"));
    }
    lv_label_set_text(s_status, text);
    piece_look(s_status_disc, who);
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
            s_pend_from = s_pend_to = -2;
            start_move(&s_ai_move, false);
        }
    }
    think();
}

/**
 * @brief A move chosen up to its take: made, or (if it makes a mill) the pieces it can take ringed.
 * @param[in] m  the moves
 * @param[in] n  how many
 * @param[in] from  the point left (-1: placed)
 * @param[in] to  where it goes
 * @return false if there's no such move
 */
static bool choose(const morris_move_t *m, int n, int from, int to)
{
    for (int i = 0; i < n; i++) {
        if (m[i].from == from && m[i].to == to) {
            if (m[i].take < 0) {
                s_pend_from = s_pend_to = -2;
                start_move(&m[i], false);
            } else {
                s_taking = true;            /* (the piece shown there, the takes ringed) */
                s_sel = -1;
                s_pend_from = from;
                s_pend_to = to;
                sfx_play(SFX_TOUCH);
                refresh();
            }
            return true;
        }
    }
    return false;
}

/**
 * @brief A point tapped: a piece placed, picked, moved, or taken.
 * @param[in] e  the event (user data: the point)
 */
static void mm_point_cb(lv_event_t *e)
{
    const int pt = (int)(intptr_t)lv_event_get_user_data(e);
    morris_move_t m[MORRIS_MAX_MOVES];
    const int n = my_moves(m);
    if (!n) {
        return;
    }
    if (s_taking) {
        for (int i = 0; i < n; i++) {
            if (m[i].from == s_pend_from && m[i].to == s_pend_to && m[i].take == pt) {
                start_move(&m[i], true);
                return;
            }
        }
        sfx_play(SFX_ERROR);                /* (not one that can be taken) */
        return;
    }
    const int t = s_g->pos.turn;
    if (morris_phase(&s_g->pos, t) == 0) {
        if (!choose(m, n, -1, pt)) {
            sfx_play(SFX_ERROR);            /* (taken) */
        }
        return;
    }
    if (s_sel >= 0 && choose(m, n, s_sel, pt)) {
        return;
    }
    int pick = -1;
    for (int i = 0; i < n; i++) {
        if (m[i].from == pt) {
            pick = pt;
        }
    }
    if (pick < 0 && morris_at(&s_g->pos, pt) == t + 1) {
        sfx_play(SFX_ERROR);                /* (yours, but shut in) */
    }
    s_sel = pick == s_sel ? -1 : pick;
    refresh();
}

/**
 * @brief Undo: the last move taken back (against the board: its reply too, back to your turn); a take being
 *        picked is called off first.
 * @param[in] e  the event
 */
static void mm_undo_tap_cb(lv_event_t *e)
{
    if (s_moving) {
        return;
    }
    if (s_taking) {
        unpick();
        refresh();
        return;
    }
    if (vs_board()) {
        if (s_g->moves <= (s_first == 1 ? 1 : 0)) {
            return;
        }
        do {
            morris_undo(s_g);
        } while (s_g->moves && s_g->pos.turn != 0);
    } else {
        morris_undo(s_g);
    }
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    unpick();
    refresh();
    think();
}

/**
 * @brief New game: the other colour begins.
 * @param[in] e  the event
 */
static void mm_new_tap_cb(lv_event_t *e)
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
static void mm_mode_cb(lv_event_t *e)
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
    s_started = false;                      /* (white begins against a new opponent) */
    new_game();
    refresh();
    think();
}

/**
 * @brief A round piece.
 * @param[in] parent  where
 * @param[in] size  its diameter
 * @return the piece
 */
static lv_obj_t *make_piece(lv_obj_t *parent, int size)
{
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, size, size);
    lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(p, size > 40 ? 4 : 3, 0);
    lv_obj_set_style_shadow_width(p, 8, 0);
    lv_obj_set_style_shadow_offset_y(p, 3, 0);
    lv_obj_set_style_shadow_opa(p, LV_OPA_40, 0);
    lv_obj_set_style_outline_color(p, lv_color_hex(TAKE_RING), 0);   /* (one a mill can take: a ring) */
    lv_obj_set_style_outline_pad(p, 1, 0);   /* (within the point's tap area: not clipped) */
    lv_obj_remove_flag(p, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scrollable(p, false);
    return p;
}

/**
 * @brief A line of the board between two grid places (across or down).
 * @param[in] x1  the first's column
 * @param[in] y1  ... row
 * @param[in] x2  the second's column
 * @param[in] y2  ... row
 */
static void make_line(int x1, int y1, int x2, int y2)
{
    lv_obj_t *l = lv_obj_create(s_board);
    lv_obj_remove_style_all(l);
    const int w = x1 == x2 ? LINE : (x2 - x1) * STEP + LINE, h = y1 == y2 ? LINE : (y2 - y1) * STEP + LINE;
    lv_obj_set_size(l, w, h);
    lv_obj_set_pos(l, MARGIN + x1 * STEP - LINE / 2, MARGIN + y1 * STEP - LINE / 2);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(l, lv_color_hex(INK), 0);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
}

/* (documented in ui_morris.h) */
void morris_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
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
    unpick();
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Morris");
    lv_obj_set_pos(t, 150, 20);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, mm_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, mm_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, mm_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* the status: a piece and a line, centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 122);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    s_status_disc = make_piece(row, 24);
    lv_obj_set_style_shadow_width(s_status_disc, 0, 0);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD, BOARD);
    lv_obj_set_pos(s_board, BOARD_X, BOARD_Y);
    lv_obj_set_style_bg_opa(s_board, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_board, lv_color_hex(WOOD), 0);
    lv_obj_set_style_radius(s_board, 12, 0);
    lv_obj_set_scrollable(s_board, false);
    for (int r = 0; r < 3; r++) {           /* the three squares, and the lines across them */
        make_line(r, r, 6 - r, r);
        make_line(r, 6 - r, 6 - r, 6 - r);
        make_line(r, r, r, 6 - r);
        make_line(6 - r, r, 6 - r, 6 - r);
    }
    make_line(3, 0, 3, 2);
    make_line(3, 4, 3, 6);
    make_line(0, 3, 2, 3);
    make_line(4, 3, 6, 3);
    for (int pt = 0; pt < MORRIS_POINTS; pt++) {
        int x, y;
        point_xy(pt, &x, &y);
        lv_obj_t *s = lv_obj_create(s_board);
        s_spot[pt] = s;
        lv_obj_remove_style_all(s);
        lv_obj_set_size(s, SPOT, SPOT);
        lv_obj_set_pos(s, x - BOARD_X - SPOT / 2, y - BOARD_Y - SPOT / 2);
        lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(s, C_ACCENT, 0);         /* (the last move's points: a glow) */
        lv_obj_set_style_border_color(s, C_ACCENT, 0);     /* (the piece picked: a ring) */
        lv_obj_set_scrollable(s, false);
        lv_obj_set_clickable(s, true);
        lv_obj_add_event_cb(s, mm_point_cb, LV_EVENT_CLICKED, (void *)(intptr_t)pt);
        lv_obj_t *mark = lv_obj_create(s);  /* the point itself */
        lv_obj_remove_style_all(mark);
        lv_obj_set_size(mark, 16, 16);
        lv_obj_center(mark);
        lv_obj_set_style_radius(mark, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(mark, lv_color_hex(INK), 0);
        lv_obj_remove_flag(mark, LV_OBJ_FLAG_CLICKABLE);
        s_pc[pt] = make_piece(s, PIECE);
        lv_obj_center(s_pc[pt]);
        lv_obj_t *d = lv_obj_create(s);
        s_dot[pt] = d;
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, DOT, DOT);
        lv_obj_center(d);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(d, C_ACCENT, 0);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < MORRIS_PIECES; i++) {
            int x, y;
            hand_xy(side, i, &x, &y);
            s_hand[side][i] = make_piece(scr, HAND_PC);
            lv_obj_set_pos(s_hand[side][i], x - HAND_PC / 2, y - HAND_PC / 2);
            piece_look(s_hand[side][i], side);
        }
    }
    s_mover = make_piece(scr, PIECE);
    lv_obj_set_hidden(s_mover, true);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_morris.h) */
void morris_ui_set_shown(bool shown)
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

/* (documented in ui_morris.h) */
bool is_morris_in_progress(void)
{
    return s_started && s_g && s_g->moves > 0 && morris_result(&s_g->pos) < 0;
}

/* (documented in ui_morris.h) */
void morris_ui_dump(games_dump_fn out)
{
    static const char *const WHO[] = {"white", "black", "draw"};
    static const char *const PHASE[] = {"place", "move", "fly"};
    if (!s_g) {
        return;
    }
    const int r = morris_result(&s_g->pos), t = s_g->pos.turn;
    morris_pos_t p;
    shown_pos(&p);
    out("MINI morris mode=%s turn=%s result=%s moves=%d busy=%d phase=%s hand=%d:%d take=%d sel=%d think=%d\n",
        games_mode_name(s_mode), WHO[t], r < 0 ? "going" : WHO[r], s_g->moves, s_moving || s_busy || boards_turn(),
        PHASE[morris_phase(&s_g->pos, t)], p.hand[0], p.hand[1], s_taking, s_sel, s_think_ms);
    for (int y = 0; y < 7; y++) {
        char line[8];
        for (int x = 0; x < 7; x++) {
            const int pt = morris_point(x, y);
            line[x] = pt < 0 ? '-' : ".wb"[morris_at(&p, pt)];
        }
        line[7] = 0;
        out("ROW %s\n", line);
    }
    out("TAP %d %d %d %d\n", BOARD_X + MARGIN, BOARD_Y + MARGIN, STEP, STEP);
}
