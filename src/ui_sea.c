/**
 * @file ui_sea.c
 * @ingroup ui_sea
 * @brief The Sea battle screen: the board's waters to fire at (big), your own fleet (small), the ships left to
 *        sink, a splash for each shot; the level tabs, Shuffle and New game.
 */
#include "ui_sea.h"
#include "ui_internal.h"
#include "sea_core.h"
#include "esp_random.h"
#include "esp_timer.h"

/* this file's own functions, in any order */
static void sea_cell_cb(lv_event_t *e);
static void sea_shuffle_tap_cb(lv_event_t *e);
static void sea_new_tap_cb(lv_event_t *e);
static void sea_mode_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);

#define BIG       50                    /**< a cell of the board's waters, px */
#define BIG_X     12                    /**< their grid's left */
#define GRID_Y    170                   /**< both grids' top */
#define SMALL     18                    /**< a cell of your own grid */
#define SMALL_X   526                   /**< its left */
#define SHIP_CELL 16                    /**< a cell of a ship in the ships-left list */
#define POLL_MS   40                    /**< the board's shot looked for */
#define AIM_MS    700                   /**< the board's shot comes this long after yours */
#define SPLASH_MS 450                   /**< a shot's ring */
#define WATER     0x1F5F99              /**< water not fired at */
#define WATER_SEEN 0x4A86C0             /**< water known (a miss, or next to a sunk ship) */
#define GRID_BG   0x0F3557              /**< between the cells */
#define SHIP      0x9AA5B1              /**< a ship afloat (yours; the board's shown at the end) */
#define HIT       0xE0522D              /**< a ship hit */
#define SUNK      0x37474F              /**< a ship sunk */

/** the level tabs */
static const char *const MODE_MAP[] = {"Easy", "Medium", "Hard", ""};
/** each ship's name, by its place in the fleet */
static const char *const SHIP_NAME[SEA_SHIPS] = {"carrier", "battleship", "cruiser", "submarine", "destroyer"};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static sea_t s_g;                       /**< the game */
static bool s_started;                  /**< s_g is set up (the first look) */
static int s_mode = 1;                  /**< 0..2: the board at SEA_EASY..SEA_HARD */
static uint32_t s_seed;                 /**< the board's aim's random state */
static int64_t s_aim_at_us;             /**< when the board fires (0: not its turn) */
static char s_said[96];                 /**< what the last shot did ("Hit!", "The board sank your destroyer") */

/* the screen */
static lv_obj_t *s_big[SEA_CELLS];      /**< the board's waters */
static lv_obj_t *s_big_mark[SEA_CELLS]; /**< a cell's cross (a hit) */
static lv_obj_t *s_big_dot[SEA_CELLS];  /**< its dot (a miss) */
static lv_obj_t *s_small[SEA_CELLS];    /**< your grid */
static lv_obj_t *s_left[SEA_SHIPS][5];  /**< the board's ships, each a row of cells (faded orange when sunk) */
static lv_obj_t *s_splash;              /**< a shot's ring */
static int s_splash_cx, s_splash_cy;    /**< its centre on the screen */
static int s_splash_max;                /**< its size at the end */
static lv_obj_t *s_status;              /**< "Your shot", "Hit! ..." */
static lv_obj_t *s_shots;               /**< "Shots: you 23, the board 22" */
static lv_obj_t *s_shuffle;             /**< Shuffle (your fleet placed again; before the first shot) */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */

/**
 * @brief A new game: both fleets placed at random, you to fire first.
 */
static void new_game(void)
{
    s_started = true;
    sea_init(&s_g, 0, esp_random());
    s_seed = esp_random() | 1u;
    s_aim_at_us = 0;
    snprintf(s_said, sizeof(s_said), "Your shot: tap the board's waters");
}

/**
 * @brief The cells a ship is in, the board's shown at the game's end.
 * @param[in] g  the grid
 * @param[in] c  the cell
 * @return true if the cell is a ship's
 */
static bool is_ship(const sea_grid_t *g, int c)
{
    return g->ship[c] != 0;
}

/**
 * @brief A cell's colour, as the side firing at it sees it (or the owner: its own ships shown).
 * @param[in] g  the grid
 * @param[in] c  the cell
 * @param[in] show_ships  the ships not hit shown too
 * @return the colour
 */
static lv_color_t sea_cell_color(const sea_grid_t *g, int c, bool show_ships)
{
    switch (g->seen[c]) {
    case SEA_MISS:
    case SEA_CLEAR:
        return lv_color_hex(WATER_SEEN);
    case SEA_HIT:
        return lv_color_hex(HIT);
    case SEA_SUNK:
        return lv_color_hex(SUNK);
    default:
        return lv_color_hex(show_ships && is_ship(g, c) ? SHIP : WATER);
    }
}

/**
 * @brief The splash's size and fade.
 * @param[in] obj  the ring
 * @param[in] v  0..256 along it
 */
static void splash_cb(void *obj, int32_t v)
{
    lv_obj_t *o = obj;
    const int32_t size = s_splash_max * (64 + v) / 320;
    lv_obj_set_size(o, size, size);
    lv_obj_set_pos(o, s_splash_cx - size / 2, s_splash_cy - size / 2);
    lv_obj_set_style_border_opa(o, (lv_opa_t)(255 - v * 255 / 256), 0);
}

/**
 * @brief A ring spreading from a cell just fired at.
 * @param[in] cell  the cell's object
 * @param[in] hit  a hit (an orange ring, else white)
 */
static void splash(lv_obj_t *cell, bool hit)
{
    lv_area_t a;
    lv_obj_get_coords(cell, &a);
    const int w = a.x2 - a.x1 + 1;
    lv_anim_delete(s_splash, splash_cb);
    s_splash_max = w * 2;
    s_splash_cx = (a.x1 + a.x2) / 2;
    s_splash_cy = (a.y1 + a.y2) / 2;
    splash_cb(s_splash, 0);
    lv_obj_set_style_border_color(s_splash, lv_color_hex(hit ? 0xFFB74D : 0xFFFFFF), 0);
    lv_obj_set_style_border_width(s_splash, w > 30 ? 4 : 3, 0);
    lv_obj_set_hidden(s_splash, false);
    lv_obj_move_foreground(s_splash);
    lv_anim_t an;
    lv_anim_init(&an);
    lv_anim_set_var(&an, s_splash);
    lv_anim_set_exec_cb(&an, splash_cb);
    lv_anim_set_values(&an, 0, 256);
    lv_anim_set_duration(&an, SPLASH_MS);
    lv_anim_set_path_cb(&an, lv_anim_path_ease_out);
    lv_anim_start(&an);
}

/**
 * @brief A shot's sound and what it says.
 * @param[in] r  what it did
 * @param[in] by_you  your shot (else the board's)
 * @param[in] k  the ship hit (0..SEA_SHIPS-1), if any
 */
static void shot_said(sea_shot_t r, bool by_you, int k)
{
    sfx_play(r == SEA_SHOT_SUNK ? SFX_UNITS_DONE : r == SEA_SHOT_HIT ? SFX_UNIT_DONE : SFX_TOUCH);
    if (by_you) {
        if (r == SEA_SHOT_SUNK) {
            snprintf(s_said, sizeof(s_said), "You sank its %s! The board aims ...", SHIP_NAME[k]);
        } else {
            snprintf(s_said, sizeof(s_said), "%s The board aims ...", r == SEA_SHOT_HIT ? "A hit!" : "A miss.");
        }
    } else if (r == SEA_SHOT_SUNK) {
        snprintf(s_said, sizeof(s_said), "The board sank your %s. Your shot", SHIP_NAME[k]);
    } else if (r == SEA_SHOT_HIT) {
        snprintf(s_said, sizeof(s_said), "The board hit your %s. Your shot", SHIP_NAME[k]);
    } else {
        snprintf(s_said, sizeof(s_said), "The board missed. Your shot");
    }
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  sea_result()
 */
static void end_sound(int r)
{
    if (r == 0) {
        sfx_play(SFX_SOLVED);
    } else if (r == 1) {
        sfx_play(SFX_ERROR);
    }
}

/**
 * @brief Draws both grids, the ships left, the status, the shots and Shuffle.
 */
static void refresh(void)
{
    if (!s_status) {
        return;
    }
    const int r = sea_result(&s_g);
    const sea_grid_t *theirs = &s_g.grid[1], *mine = &s_g.grid[0];
    for (int c = 0; c < SEA_CELLS; c++) {
        lv_obj_set_style_bg_color(s_big[c], sea_cell_color(theirs, c, r == 1), 0);   /* (lost: its ships shown) */
        const int seen = theirs->seen[c];
        lv_label_set_text(s_big_mark[c], seen == SEA_HIT || seen == SEA_SUNK ? LV_SYMBOL_CLOSE : "");
        lv_obj_set_hidden(s_big_dot[c], seen != SEA_MISS);
        lv_obj_set_style_border_width(s_big[c], c == s_g.last[0] ? 3 : 0, 0);
        lv_obj_set_style_bg_color(s_small[c], sea_cell_color(mine, c, true), 0);
        lv_obj_set_style_border_width(s_small[c], c == s_g.last[1] ? 2 : 0, 0);
    }
    for (int k = 0; k < SEA_SHIPS; k++) {
        const bool sunk = is_sea_sunk(theirs, k);
        for (int i = 0; i < sea_ship_len(k); i++) {
            lv_obj_set_style_bg_color(s_left[k][i], lv_color_hex(sunk ? HIT : SHIP), 0);
            lv_obj_set_style_bg_opa(s_left[k][i], sunk ? LV_OPA_40 : LV_OPA_COVER, 0);
        }
    }
    if (r == 0) {
        lv_label_set_text_fmt(s_status, "You win! The board's fleet is sunk in %d shots", s_g.shots[0]);
    } else if (r == 1) {
        lv_label_set_text(s_status, "The board wins: your fleet is sunk");
    } else {
        lv_label_set_text(s_status, s_said);
    }
    lv_label_set_text_fmt(s_shots, "Shots\nyou %d\nthe board %d", s_g.shots[0], s_g.shots[1]);
    lv_obj_set_state(s_shuffle, LV_STATE_DISABLED, s_g.shots[0] + s_g.shots[1] > 0);
}

/**
 * @brief Fires the board's shot when it's due.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    if (!s_aim_at_us || esp_timer_get_time() < s_aim_at_us) {
        return;
    }
    s_aim_at_us = 0;
    if (s_g.turn != 1 || sea_result(&s_g) >= 0) {
        return;
    }
    const int c = sea_ai_shot(&s_g.grid[0], (sea_level_t)s_mode, &s_seed);
    const sea_shot_t r = sea_fire(&s_g, c);
    if (r == SEA_SHOT_BAD) {
        return;
    }
    shot_said(r, false, s_g.grid[0].ship[c] - 1);
    splash(s_small[c], r != SEA_SHOT_MISS);
    refresh();
    end_sound(sea_result(&s_g));
}

/**
 * @brief A cell of the board's waters tapped: your shot there.
 * @param[in] e  the event (user data: the cell)
 */
static void sea_cell_cb(lv_event_t *e)
{
    const int c = (int)(intptr_t)lv_event_get_user_data(e);
    if (s_g.turn != 0 || sea_result(&s_g) >= 0 || s_g.grid[1].seen[c] != SEA_UNKNOWN) {
        return;
    }
    const sea_shot_t r = sea_fire(&s_g, c);
    if (r == SEA_SHOT_BAD) {
        return;
    }
    shot_said(r, true, s_g.grid[1].ship[c] - 1);
    splash(s_big[c], r != SEA_SHOT_MISS);
    if (sea_result(&s_g) < 0) {
        s_aim_at_us = esp_timer_get_time() + AIM_MS * 1000;
    }
    refresh();
    end_sound(sea_result(&s_g));
}

/**
 * @brief Shuffle: your fleet placed again (before the first shot).
 * @param[in] e  the event
 */
static void sea_shuffle_tap_cb(lv_event_t *e)
{
    if (s_g.shots[0] + s_g.shots[1]) {
        return;
    }
    uint32_t r = esp_random() | 1u;
    sea_deal(&s_g.grid[0], &r);
    refresh();
}

/**
 * @brief New game: both fleets placed again.
 * @param[in] e  the event
 */
static void sea_new_tap_cb(lv_event_t *e)
{
    new_game();
    refresh();
}

/**
 * @brief A level tab: a new game against it.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void sea_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 2 || (int)sel == s_mode) {
        return;
    }
    s_mode = (int)sel;
    new_game();
    refresh();
}

/**
 * @brief A square cell of a grid.
 * @param[in] parent  the grid
 * @param[in] x  its left
 * @param[in] y  its top
 * @param[in] size  its side
 * @return the cell
 */
static lv_obj_t *make_cell(lv_obj_t *parent, int x, int y, int size)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, size, size);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, size > 30 ? 4 : 2, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(0xFFD54F), 0);   /* (the last shot: a frame) */
    lv_obj_set_scrollable(o, false);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

/**
 * @brief A grid's frame (the dark water between its cells).
 * @param[in] scr  the screen
 * @param[in] x  its left
 * @param[in] y  its top
 * @param[in] cell  a cell's step
 * @return the frame
 */
static lv_obj_t *make_grid(lv_obj_t *scr, int x, int y, int cell)
{
    lv_obj_t *g = lv_obj_create(scr);
    lv_obj_remove_style_all(g);
    lv_obj_set_size(g, SEA_N * cell + 2, SEA_N * cell + 2);
    lv_obj_set_pos(g, x - 1, y - 1);
    lv_obj_set_style_bg_opa(g, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(g, lv_color_hex(GRID_BG), 0);
    lv_obj_set_style_radius(g, 6, 0);
    lv_obj_set_scrollable(g, false);
    return g;
}

/* (documented in ui_sea.h) */
void sea_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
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
    lv_label_set_text(t, "Sea battle");
    lv_obj_set_pos(t, 150, 20);
    s_shuffle = make_btn(scr, 556, 10, 72, 52, LV_SYMBOL_SHUFFLE, &lv_font_montserrat_24, sea_shuffle_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_shuffle, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, sea_new_tap_cb, NULL);   /* New game */

    lv_obj_t *tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(tabs, 0, 0);
    lv_obj_set_size(tabs, SCR_W - 24, 44);
    lv_obj_set_pos(tabs, 12, 72);
    lv_obj_add_event_cb(tabs, sea_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_status = make_label(scr, &lv_font_montserrat_20, C_TEXT);
    lv_obj_set_width(s_status, SCR_W - 24);
    lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_status, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(s_status, 12, 130);

    lv_obj_t *big = make_grid(scr, BIG_X, GRID_Y, BIG);
    for (int c = 0; c < SEA_CELLS; c++) {
        lv_obj_t *o = make_cell(big, 1 + (c % SEA_N) * BIG + 1, 1 + (c / SEA_N) * BIG + 1, BIG - 2);
        s_big[c] = o;
        lv_obj_set_clickable(o, true);
        lv_obj_add_event_cb(o, sea_cell_cb, LV_EVENT_CLICKED, (void *)(intptr_t)c);
        s_big_mark[c] = make_label(o, &lv_font_montserrat_24, lv_color_white());
        lv_obj_center(s_big_mark[c]);
        lv_obj_t *d = lv_obj_create(o);
        s_big_dot[c] = d;
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, 12, 12);
        lv_obj_center(d);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_80, 0);
        lv_obj_set_style_bg_color(d, lv_color_white(), 0);
        lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_t *l = make_label(scr, &lv_font_montserrat_16, C_MUTED);
    lv_label_set_text(l, "Your fleet");
    lv_obj_set_pos(l, SMALL_X, GRID_Y - 2);
    lv_obj_t *small = make_grid(scr, SMALL_X, GRID_Y + 22, SMALL);
    for (int c = 0; c < SEA_CELLS; c++) {
        s_small[c] = make_cell(small, 1 + (c % SEA_N) * SMALL + 1, 1 + (c / SEA_N) * SMALL + 1, SMALL - 2);
    }

    l = make_label(scr, &lv_font_montserrat_16, C_MUTED);
    lv_label_set_text(l, "Ships to sink");
    const int list_y = GRID_Y + 22 + SEA_N * SMALL + 18;
    lv_obj_set_pos(l, SMALL_X, list_y);
    for (int k = 0; k < SEA_SHIPS; k++) {
        for (int i = 0; i < sea_ship_len(k); i++) {
            s_left[k][i] = make_cell(scr, SMALL_X + i * (SHIP_CELL + 2), list_y + 26 + k * (SHIP_CELL + 8), SHIP_CELL);
        }
    }
    s_shots = make_label(scr, &lv_font_montserrat_16, C_MUTED);
    lv_obj_set_pos(s_shots, SMALL_X, list_y + 26 + SEA_SHIPS * (SHIP_CELL + 8) + 10);

    s_splash = lv_obj_create(scr);
    lv_obj_remove_style_all(s_splash);
    lv_obj_set_style_radius(s_splash, LV_RADIUS_CIRCLE, 0);
    lv_obj_remove_flag(s_splash, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_hidden(s_splash, true);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_sea.h) */
void sea_ui_set_shown(bool shown)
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

/* (documented in ui_sea.h) */
bool is_sea_in_progress(void)
{
    return s_started && s_g.shots[0] > 0 && sea_result(&s_g) < 0;
}

/* (documented in ui_sea.h) */
void sea_ui_dump(games_dump_fn out)
{
    static const char *const LEVEL[] = {"easy", "medium", "hard"};
    static const char SEEN[] = ".ox#-";
    const int r = sea_result(&s_g);
    int afloat[2] = {0, 0};
    for (int side = 0; side < 2; side++) {
        for (int k = 0; k < SEA_SHIPS; k++) {
            afloat[side] += !is_sea_sunk(&s_g.grid[side], k);
        }
    }
    out("MINI sea mode=%s turn=%s result=%s shots=%d:%d afloat=%d:%d busy=%d\n", LEVEL[s_mode],
        s_g.turn ? "board" : "you", r < 0 ? "going" : r ? "board" : "you", s_g.shots[0], s_g.shots[1], afloat[0],
        afloat[1], s_aim_at_us != 0);
    for (int y = 0; y < SEA_N; y++) {               /* the board's waters, as you know them */
        char line[SEA_N + 1];
        for (int x = 0; x < SEA_N; x++) {
            line[x] = SEEN[s_g.grid[1].seen[y * SEA_N + x]];
        }
        line[SEA_N] = 0;
        out("ROW %s\n", line);
    }
    for (int y = 0; y < SEA_N; y++) {               /* yours: your ships shown (s) */
        char line[SEA_N + 1];
        for (int x = 0; x < SEA_N; x++) {
            const int c = y * SEA_N + x, seen = s_g.grid[0].seen[c];
            line[x] = seen == SEA_UNKNOWN && s_g.grid[0].ship[c] ? 's' : SEEN[seen];
        }
        line[SEA_N] = 0;
        out("OWN %s\n", line);
    }
    games_dump_tap(out, s_big[0], s_big[1], s_big[SEA_N]);
}
