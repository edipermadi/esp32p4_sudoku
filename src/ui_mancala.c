/**
 * @file ui_mancala.c
 * @ingroup ui_mancala
 * @brief The Mancala screen: the board (drawn by hand), the sowing shown seed by seed, the opponent tabs, Undo
 *        and New game; the board's own moves searched in a task on core 0.
 */
#include "ui_mancala.h"
#include "ui_internal.h"
#include "mancala_core.h"
#include "ui_settings.h"
#include "avatars.h"
#include "avatar_store.h"
#include "avatar_search_core.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>

/* this file's own functions, in any order */
static void mc_board_cb(lv_event_t *e);
static void mc_draw_cb(lv_event_t *e);
static void mc_undo_tap_cb(lv_event_t *e);
static void mc_new_tap_cb(lv_event_t *e);
static void mc_mode_cb(lv_event_t *e);
static void mc_rule_cb(lv_event_t *e);
static void poll(lv_timer_t *t);
static void refresh(void);
static void pit_xy(int pit, int *x, int *y);

#define BOARD_W  696                    /**< the board's size */
#define BOARD_H  300
#define BOARD_Y  196                    /**< its top */
#define STORE_W  88                     /**< a store's width */
#define PITCH    80                     /**< between pits' centres */
#define PITS_X   108                    /**< the pits' row's left, on the board */
#define PIT_R    35                     /**< a pit's radius */
#define TOP_Y    92                     /**< the top row's centres, on the board */
#define BOT_Y    208                    /**< the bottom row's */
#define SEED_R   6                      /**< a seed's radius */
#define POLL_MS  40                     /**< the board's move and the sowing looked at */
#define THINK_MS 450                    /**< the board's move shown no sooner than this after the last */
#define WOOD     0xC8964E               /**< the board */
#define HOLLOW_T 0x6A4418               /**< a pit's and a store's top (in its own shadow: concave, lit from above) */
#define HOLLOW_B 0xB2803E               /**< ... its bottom (catching the light) */
#define RIM_DARK 0x8E6230               /**< the wood's edge over a hollow (shadow) */
#define RIM_LIT  0xE6BD7C               /**< ... under it (the lip, lit) */
#define TEAM_1   0x2F7BD9               /**< player 1's colour (blue): its row's and its store's counts */
#define TEAM_2   0xD9433A               /**< player 2's (red) */
#define LIFT     18                     /**< the hand sowing: px over the board (a fist; lower, open)  */
#define RISE_MS  300                    /**< ... coming down to the pit, and lifting the seeds */
#define GLIDE_MS 200                    /**< ... gliding to the next pit (GLIDE_FAST_MS: more than 12 seeds) */
#define GLIDE_FAST_MS 110
#define CAPTURE_MS 500                  /**< a capture gliding into the store */
#define FACE_PX  30                     /**< a row's emoji, px (the set's are AVATAR_SIZE) */

/** the opponent tabs: mode 0 is two players, 1..3 the board at MANCALA_EASY..MANCALA_HARD */
static const char *const MODE_MAP[] = {"2 players", "Easy", "Medium", "Hard", ""};

/** the seeds' colours */
static const uint32_t SEED_COLOR[] = {0x4E9BE6, 0xE65A4E, 0x5BBF6A, 0xF2C14E, 0xB07CDB, 0xF4F1EA};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static mancala_t s_g;                   /**< the game */
static bool s_started;                  /**< s_g is set up */
static int s_mode;                      /**< 0 two players, 1..3 against the board (Easy..Hard) */
static mancala_rule_t s_rule;           /**< the rules (the dropdown) */
static int s_first;                     /**< who began this game (alternates) */

/* the sowing being shown: s_show is what's drawn, catching up with s_g one seed a step */
static uint8_t s_show[MANCALA_CELLS];   /**< the seeds drawn in each pit */
static mancala_sow_t s_sow;             /**< the move being shown */
static int s_step = -1;                 /**< its next step: 0..n-1 the seeds, n the capture, n+1 the sweep; -1 none */
static int s_hot = -1;                  /**< the pit the last seed went into (a ring), -1: none */
static int64_t s_step_us;               /**< when the last step was shown */
static int64_t s_wait_us;               /**< ... and how long until the next */
static int s_carry;                     /**< the seeds in the handful being sown (drawn over the board), 0: none */
static bool s_over;                     /**< the hand has glided over the next pit (it drops a seed next) */
static bool s_hand_on;                  /**< the hand is shown (a move being sown) */
static bool s_open;                     /**< ... open (grabbing, or dropping a seed), else a fist */
static bool s_grabbed;                  /**< ... has taken the pit's seeds */
static int s_hx[2], s_hy[2], s_hl[2];   /**< its glide: from and to, its x, the board under it (y), its lift */
static int32_t s_ht;                    /**< ... how far along, 0..1024 (animated) */
static bool s_again;                    /**< the last move gave its player another turn (the status says so) */

/* the board's player: one search at a time, in think_task */
static volatile bool s_busy;            /**< a search is running */
static volatile bool s_done;            /**< its move is ready (s_ai_pit) */
static volatile int s_ai_pit;           /**< the move it found */
static int s_job_gen;                   /**< the game (s_gen) it's for */
static int s_gen;                       /**< bumped by Undo / New game / the tabs: a search for before is ignored */
static mancala_t s_job;                 /**< the position it searches */
static mancala_level_t s_job_level;     /**< at what strength */
static int64_t s_asked_us;              /**< when it was asked (THINK_MS) */
static volatile int s_think_ms = -1;    /**< the last search's time, ms (-1: none yet; devctl mini) */

/* the screen */
static lv_obj_t *s_board;               /**< the board (drawn by mc_draw_cb()) */
static lv_obj_t *s_status;              /**< "Your turn", "The board wins 30 - 18" ... */
static lv_obj_t *s_undo;                /**< Undo */
static lv_obj_t *s_tabs;                /**< the opponent tabs */
static lv_obj_t *s_row[2];              /**< each player's row's name (player 1's under the board), emoji and text */
static lv_obj_t *s_row_face[2];         /**< ... its emoji */
static lv_obj_t *s_row_text[2];         /**< ... its text */
static int s_face[2] = {-1, -1};        /**< each player's emoji (an avatar; the board's the robot), -1: none */
static lv_timer_t *s_timer;             /**< poll(), while the page is shown */

/**
 * @brief The board plays player 2 in this game.
 * @return true if so (any mode but two players)
 */
static bool vs_board(void)
{
    return s_mode > 0;
}

/**
 * @brief A move is being shown: taps and the board wait.
 * @return true if so
 */
static bool is_sowing(void)
{
    return s_step >= 0;
}

/**
 * @brief It's the board's turn (against it, the game going on).
 * @return true if so
 */
static bool boards_turn(void)
{
    return vs_board() && mancala_result(&s_g) < 0 && mancala_turn(&s_g) == 1;
}

/**
 * @brief The board's search (core 0): s_job at s_job_level; the move in s_ai_pit.
 * @param[in] arg  unused
 */
static void think_task(void *arg)
{
    const int64_t t0 = esp_timer_get_time();
    uint32_t nodes;
    const int pit = mancala_best_move(&s_job, s_job_level, esp_random(), &nodes);
    printf("mancala: %s move %d, %u positions, %d ms, stack left %u\n", MODE_MAP[s_job_level + 1], pit,
           (unsigned)nodes, (int)((esp_timer_get_time() - t0) / 1000), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    s_think_ms = (int)((esp_timer_get_time() - t0) / 1000);
    s_ai_pit = pit;
    s_done = true;
    s_busy = false;
    vTaskDelete(NULL);
}

/**
 * @brief Starts the board's search, if it's its turn and none is running.
 */
static void think(void)
{
    if (!boards_turn() || s_busy || is_sowing() || (s_done && s_job_gen == s_gen)) {
        return;
    }
    s_job = s_g;
    s_job_level = (mancala_level_t)(s_mode - 1);
    s_job_gen = s_gen;
    s_done = false;
    s_busy = true;
    s_asked_us = esp_timer_get_time();
    if (xTaskCreatePinnedToCore(think_task, "mancala", 4096, NULL, 2, NULL, 0) != pdPASS) {
        s_busy = false;                     /* (tried again at the next poll) */
    }
}

/**
 * @brief The drawn seeds caught up with the game, no move being shown.
 */
static void show_now(void)
{
    memcpy(s_show, s_g.pos.pit, sizeof(s_show));
    s_step = -1;
    s_hot = -1;
    s_carry = 0;
    s_hand_on = false;
    lv_anim_delete(&s_ht, NULL);
}

/**
 * @brief An avatar found by its name (avatar_words(): the name, then ':').
 * @param[in] name  "robot"
 * @return the avatar, -1 if none is called that
 */
static int avatar_named(const char *name)
{
    const size_t n = strlen(name);
    for (int i = 0; i < AVATAR_WORD_COUNT; i++) {
        const char *w = avatar_words(i);
        if (!strncmp(w, name, n) && (w[n] == ':' || !w[n])) {
            return i;
        }
    }
    return -1;
}

/**
 * @brief A face at random: an avatar of the first group (Smileys & Emotion) with "face" in its name.
 * @param[in] not  an avatar not to pick (the other player's), -1: any
 * @return the avatar
 */
static int random_face(int not)
{
    const int end = avatar_group_first(1);
    int pick = 0, seen = 0;
    for (int i = 0; i < end; i++) {
        const char *w = avatar_words(i), *colon = strchr(w, ':');
        const char *f = strstr(w, "face");
        if (i != not && f && (!colon || f < colon) && esp_random() % (uint32_t)++seen == 0) {
            pick = i;                           /* (one of them, each as likely: reservoir sampling) */
        }
    }
    return pick;
}

/**
 * @brief Each player's emoji for this game: against the board a face for you and the robot for it, between two
 *        players a face each (two different ones).
 */
static void pick_faces(void)
{
    s_face[0] = random_face(-1);
    s_face[1] = vs_board() ? avatar_named("robot") : random_face(s_face[0]);
}

/**
 * @brief A new game, the other player beginning (player 1 the first time).
 */
static void new_game(void)
{
    s_first = s_started ? s_first ^ 1 : 0;
    s_started = true;
    mancala_init(&s_g, s_first, s_rule);
    pick_faces();
    s_again = false;
    s_gen++;
    s_done = false;
    show_now();
}

/**
 * @brief The sound for the game's end.
 * @param[in] r  mancala_result()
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
 * @brief Where the handful is now, between where it glides from and to.
 * @param[out] x  its centre, px from the board's left
 * @param[out] ground  the board under it (its shadow), px from the board's top
 * @param[out] lift  how far over the board it is, px
 */
static void hand_pos(int *x, int *ground, int *lift)
{
    *x = s_hx[0] + (s_hx[1] - s_hx[0]) * s_ht / 1024;
    *ground = s_hy[0] + (s_hy[1] - s_hy[0]) * s_ht / 1024;
    *lift = s_hl[0] + (s_hl[1] - s_hl[0]) * s_ht / 1024;
}

/**
 * @brief The screen area the handful covers now (its seeds, its count and its shadow).
 * @param[out] a  gets it
 */
static void hand_area(lv_area_t *a)
{
    lv_area_t co;
    lv_obj_get_coords(s_board, &co);
    int x, g, l;
    hand_pos(&x, &g, &l);
    *a = (lv_area_t) {co.x1 + x - 70, co.y1 + g - l - 70, co.x1 + x + 70, co.y1 + g + 70};
}

/**
 * @brief A step of the handful's glide: what it covered and what it covers now redrawn.
 * @param[in] var  unused (&s_ht)
 * @param[in] v  the glide's progress, 0..1024
 */
static void hand_anim_cb(void *var, int32_t v)
{
    lv_area_t a;
    hand_area(&a);
    lv_obj_invalidate_area(s_board, &a);
    s_ht = v;
    hand_area(&a);
    lv_obj_invalidate_area(s_board, &a);
}

/**
 * @brief Sends the handful gliding over a pit (from where it is now).
 * @param[in] pit  the pit or store
 * @param[in] lift  how far over the board it ends, px
 * @param[in] ms  how long the glide takes (0: there at once)
 */
static void hand_move(int pit, int lift, int ms)
{
    int x, g, l;
    hand_pos(&x, &g, &l);
    lv_anim_delete(&s_ht, NULL);
    s_hx[0] = x;
    s_hy[0] = g;
    s_hl[0] = l;
    pit_xy(pit, &s_hx[1], &s_hy[1]);
    s_hl[1] = lift;
    if (ms <= 0) {
        s_hx[0] = s_hx[1];
        s_hy[0] = s_hy[1];
        s_hl[0] = s_hl[1];
        s_ht = 0;
        return;
    }
    s_ht = 0;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &s_ht);
    lv_anim_set_duration(&a, (uint32_t)ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_values(&a, 0, 1024);
    lv_anim_set_exec_cb(&a, hand_anim_cb);
    lv_anim_start(&a);
}

/**
 * @brief Sows a pit for the player to move and starts showing it: its seeds lift out as a handful.
 * @param[in] pit  the pit
 */
static void sow(int pit)
{
    memcpy(s_show, s_g.pos.pit, sizeof(s_show));
    if (!mancala_play(&s_g, pit, &s_sow)) {
        return;
    }
    s_again = s_sow.again;
    s_carry = 0;                            /* (the hand comes down open over the pit; it grabs at the next step) */
    s_hand_on = true;
    s_open = true;
    s_grabbed = false;
    hand_move(pit, LIFT, 0);
    hand_move(pit, 4, RISE_MS);
    s_over = false;
    s_hot = pit;
    s_step = 0;
    s_step_us = esp_timer_get_time();
    s_wait_us = (RISE_MS + 80) * 1000;
    lv_obj_invalidate(s_board);
    refresh();
}

/**
 * @brief The next step of the move being shown, when it's due: the handful glides over the next pit, then drops
 *        a seed in it; then the capture lifts out and glides into the store; then the sweep.
 */
static void sow_step(void)
{
    const int n = s_sow.n;
    const int64_t now = esp_timer_get_time();
    if (now - s_step_us < s_wait_us) {
        return;
    }
    s_step_us = now;
    if (!s_grabbed) {                       /* the fist closes on the seeds, and lifts */
        s_show[s_sow.from] = 0;
        s_carry = n;
        s_open = false;
        s_grabbed = true;
        hand_move(s_sow.from, LIFT, RISE_MS);
        s_wait_us = (RISE_MS + 40) * 1000;
        sfx_play(SFX_TOUCH);
        lv_obj_invalidate(s_board);
        return;
    }
    if (s_step < n) {
        if (!s_over) {                      /* a fist, over the next pit */
            const int ms = n > 12 ? GLIDE_FAST_MS : GLIDE_MS;
            s_open = false;
            hand_move(s_sow.path[s_step], LIFT, ms);
            s_over = true;
            s_wait_us = (ms + 20) * 1000;
            return;
        }
        s_hot = s_sow.path[s_step];         /* the hand opens: a seed dropped in */
        s_show[s_hot]++;
        s_carry--;
        s_step++;
        s_over = false;
        s_open = true;
        s_wait_us = (n > 12 ? 60 : 160) * 1000;
        sfx_play(SFX_TOUCH);
        if (s_step == n && !s_sow.took && !s_sow.ended) {
            s_step = n + 2;                 /* (nothing more: done at the next step) */
            s_wait_us = 250 * 1000;
        }
    } else if (s_step == n) {
        s_wait_us = 300 * 1000;
        if (s_sow.took) {                   /* the capture: its pits lifted out, into the store */
            const int last = s_sow.path[n - 1], store = s_sow.from < 7 ? 6 : 13;
            for (int p = 0; p < MANCALA_CELLS; p++) {
                if (s_sow.took & (1u << p)) {
                    s_show[p] = 0;
                }
            }
            s_carry = s_sow.captured;
            s_open = false;
            hand_move(last, LIFT, 0);
            hand_move(store, LIFT, CAPTURE_MS);
            s_hot = store;
            s_wait_us = (CAPTURE_MS + 150) * 1000;
            sfx_play(SFX_UNIT_DONE);
        }
        s_step = s_sow.ended ? n + 1 : n + 2;
    } else if (s_step == n + 1) {           /* the end: each row into its store */
        show_now();
        s_step = n + 2;
        s_wait_us = 400 * 1000;
        lv_obj_invalidate(s_board);
        refresh();
        return;
    } else {
        show_now();
        refresh();
        end_sound(mancala_result(&s_g));
        think();
    }
    lv_obj_invalidate(s_board);
}

/**
 * @brief A pit's centre on the board.
 * @param[in] pit  0..13
 * @param[out] x  gets it, px from the board's left
 * @param[out] y  ... from its top
 */
static void pit_xy(int pit, int *x, int *y)
{
    if (pit == 6 || pit == 13) {
        *x = pit == 6 ? BOARD_W - 12 - STORE_W / 2 : 12 + STORE_W / 2;
        *y = BOARD_H / 2;
    } else if (pit < 6) {
        *x = PITS_X + PITCH / 2 + pit * PITCH;
        *y = BOT_Y;
    } else {
        *x = PITS_X + PITCH / 2 + (12 - pit) * PITCH;
        *y = TOP_Y;
    }
}

/**
 * @brief Text on the board.
 * @param[in] layer  where
 * @param[in] text  the text
 * @param[in] cx  its centre, px on the screen
 * @param[in] cy  ...
 * @param[in] font  its font
 * @param[in] color  its colour
 */
static void draw_text(lv_layer_t *layer, const char *text, int cx, int cy, const lv_font_t *font, lv_color_t color)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = text;
    d.text_local = 1;
    d.font = font;
    d.color = color;
    d.align = LV_TEXT_ALIGN_CENTER;
    const int h = lv_font_get_line_height(font);
    const lv_area_t a = {cx - 40, cy - h / 2, cx + 40, cy + h / 2};
    lv_draw_label(layer, &d, &a);
}

/**
 * @brief A rounded box of the hand, in its own coordinates: u across (+ to the screen's right), v along it (+ toward
 *        the fingertips); drawn with an outline.
 * @param[in] layer  where
 * @param[in] cx  the hand's anchor (v = 0), px on the screen
 * @param[in] cy  ...
 * @param[in] dir  -1: the fingers point up the screen, 1: down
 * @param[in] u0  the box's left
 * @param[in] u1  its right
 * @param[in] v0  its end nearer the wrist
 * @param[in] v1  its end nearer the fingertips
 * @param[in] radius  its corners' radius
 * @param[in] fill  its colour
 * @param[in] line  its outline's
 */
static void hand_box(lv_layer_t *layer, int cx, int cy, int dir, int u0, int u1, int v0, int v1, int radius,
                     uint32_t fill, uint32_t line)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = radius;
    d.bg_color = lv_color_hex(fill);
    d.border_width = 1;
    d.border_color = lv_color_hex(line);
    const int ya = cy + dir * v0, yb = cy + dir * v1;
    const lv_area_t a = {cx + u0, ya < yb ? ya : yb, cx + u1, ya < yb ? yb : ya};
    lv_draw_rect(layer, &d, &a);
}

/**
 * @brief Draws the hand sowing, seen from above: a fist carrying the seeds, or open (the fingers spread) dropping
 *        one; a person's (skin, a sleeve of the player's colour) or the board's (metal); its shadow on the board
 *        and how many seeds it holds.
 * @param[in] layer  where
 * @param[in] x  over this point, px on the screen
 * @param[in] ground  the board under it (its shadow), px on the screen
 * @param[in] lift  how high it is, px
 */
static void draw_hand(lv_layer_t *layer, int x, int ground, int lift)
{
    const bool robot = vs_board() && s_sow.from >= 7;
    const int dir = s_sow.from < 7 ? -1 : 1;            /* (player 1 reaches up from the bottom, player 2 down) */
    const uint32_t skin = robot ? 0xBAC4CE : 0xF2C596, line = robot ? 0x4A5560 : 0x9A6642;
    const uint32_t sleeve = robot ? 0x7C8894 : s_sow.from < 7 ? TEAM_1 : TEAM_2;
    const int cy = ground - lift;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);                          /* the shadow */
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = lv_color_black();
    d.bg_opa = (lv_opa_t)(LV_OPA_30 - lift / 3);
    const lv_area_t sh = {x - 18 + 6, ground - 12 + 8 - dir * 12, x + 18 + 6, ground + 12 + 8 - dir * 12};
    lv_draw_rect(layer, &d, &sh);
    hand_box(layer, x, cy, dir, -11, 11, -64, -26, 4, sleeve, line);           /* the sleeve / the forearm */
    if (robot) {
        hand_box(layer, x, cy, dir, -12, 12, -46, -40, 2, 0x5E6A76, line);     /* (a joint) */
    }
    if (s_open) {                                       /* the fingers spread, the thumb out */
        static const int len[4] = {15, 20, 21, 17};
        for (int k = 0; k < 4; k++) {
            const int u = -15 + k * 8 + (k - 1) * 1;
            hand_box(layer, x, cy, dir, u, u + 7, -6, len[k], 3, skin, line);
        }
        hand_box(layer, x, cy, dir, dir < 0 ? -26 : 15, dir < 0 ? -15 : 26, -22, -8, 4, skin, line);
    }
    hand_box(layer, x, cy, dir, -16, 16, -30, 0, 9, skin, line);                /* the palm (the back of it) */
    if (!s_open) {                                      /* a fist: the knuckles, the thumb tucked in */
        for (int k = 0; k < 4; k++) {
            const int u = -16 + k * 8;
            hand_box(layer, x, cy, dir, u, u + 8, -6, 4, 3, skin, line);
        }
        hand_box(layer, x, cy, dir, dir < 0 ? -18 : 6, dir < 0 ? -6 : 18, -18, -6, 4, skin, line);
    }
    if (robot) {                                        /* (a rivet) */
        hand_box(layer, x, cy, dir, -3, 3, -18, -12, 3, 0x5E6A76, 0x5E6A76);
    }
    if (s_carry > 0) {                                  /* how many it holds */
        char t[8];
        snprintf(t, sizeof(t), "%d", s_carry);
        const int px = x > BOARD_W - 40 ? x - 46 : x + 46, py = cy + dir * -16;
        lv_draw_rect_dsc_init(&d);
        d.radius = LV_RADIUS_CIRCLE;
        d.bg_color = lv_color_white();
        d.border_width = 2;
        d.border_color = lv_color_hex(s_sow.from < 7 ? TEAM_1 : TEAM_2);
        const lv_area_t pill = {px - 18, py - 14, px + 18, py + 14};
        lv_draw_rect(layer, &d, &pill);
        draw_text(layer, t, px, py, &lv_font_montserrat_22, lv_color_hex(s_sow.from < 7 ? TEAM_1 : TEAM_2));
    }
}

/**
 * @brief Draws the board: the stores and pits, their seeds as marbles, the counts, and a ring on the pit the
 *        last seed went into.
 * @param[in] e  the event (LV_EVENT_DRAW_MAIN_END)
 */
static void mc_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t co;
    lv_obj_get_coords(s_board, &co);
    lv_draw_rect_dsc_t d;
    for (int pit = 0; pit < MANCALA_CELLS; pit++) {
        int x, y;
        pit_xy(pit, &x, &y);
        x += co.x1;
        y += co.y1;
        const bool store = pit == 6 || pit == 13;
        const int hw = store ? STORE_W / 2 : PIT_R, hh = store ? BOARD_H / 2 - 12 : PIT_R;
        /* a hollow, lit from above: the wood's edge dark over it and lit under it (the lip), and inside the top
           in shadow, the bottom in the light */
        lv_draw_rect_dsc_init(&d);
        d.radius = store ? STORE_W / 2 : LV_RADIUS_CIRCLE;
        d.bg_color = lv_color_hex(RIM_DARK);
        const lv_area_t up = {x - hw - 2, y - hh - 3, x + hw + 2, y + hh};
        lv_draw_rect(layer, &d, &up);
        d.bg_color = lv_color_hex(RIM_LIT);
        const lv_area_t down = {x - hw - 2, y - hh, x + hw + 2, y + hh + 3};
        lv_draw_rect(layer, &d, &down);
        d.bg_color = lv_color_hex(HOLLOW_T);
        d.bg_grad.dir = LV_GRAD_DIR_VER;
        d.bg_grad.stops_count = 2;
        d.bg_grad.stops[0].color = lv_color_hex(HOLLOW_T);
        d.bg_grad.stops[0].opa = LV_OPA_COVER;
        d.bg_grad.stops[0].frac = 0;
        d.bg_grad.stops[1].color = lv_color_hex(HOLLOW_B);
        d.bg_grad.stops[1].opa = LV_OPA_COVER;
        d.bg_grad.stops[1].frac = 255;
        d.border_width = pit == s_hot ? 4 : 0;
        d.border_color = C_ACCENT;
        const lv_area_t a = {x - hw, y - hh, x + hw, y + hh};
        lv_draw_rect(layer, &d, &a);
        /* the seeds: a spiral in a pit, rows of four in a store (at most what fits; the count is exact) */
        const int n = s_show[pit], shown = store ? (n < 48 ? n : 48) : (n < 19 ? n : 19);
        lv_draw_rect_dsc_init(&d);
        d.radius = LV_RADIUS_CIRCLE;
        d.border_width = 1;
        d.border_color = lv_color_hex(0x3A2A14);
        d.border_opa = LV_OPA_50;
        for (int k = 0; k < shown; k++) {
            int sx, sy;
            if (store) {
                sx = x - 24 + (k % 4) * 16 + ((k / 4) % 2) * 4;
                sy = y + hh - 18 - (k / 4) * 16;
            } else {
                const float ang = (float)k * 2.39996f + (float)pit, r = 6.2f * sqrtf((float)k);
                sx = x + (int)(r * cosf(ang));
                sy = y + (int)(r * sinf(ang));
            }
            d.bg_color = lv_color_hex(SEED_COLOR[(k * 7 + pit * 3) % 6]);
            const lv_area_t s = {sx - SEED_R, sy - SEED_R, sx + SEED_R, sy + SEED_R};
            lv_draw_rect(layer, &d, &s);
        }
        /* the count on a pill of its player's colour: blue player 1 (the bottom row, the right store), red player 2 */
        char t[8];
        snprintf(t, sizeof(t), "%d", n);
        const int ty = store ? y - hh + 24 : pit < 6 ? y + PIT_R + 20 : y - PIT_R - 20;
        const int pw = store ? 30 : 22, ph = store ? 19 : 15;
        lv_draw_rect_dsc_init(&d);
        d.radius = LV_RADIUS_CIRCLE;
        d.bg_color = lv_color_hex(pit < 7 ? TEAM_1 : TEAM_2);
        const lv_area_t pill = {x - pw, ty - ph, x + pw, ty + ph};
        lv_draw_rect(layer, &d, &pill);
        draw_text(layer, t, x, ty, store ? &lv_font_montserrat_28 : &lv_font_montserrat_22, lv_color_white());
    }
    if (s_hand_on) {
        int hx, g, l;
        hand_pos(&hx, &g, &l);
        draw_hand(layer, co.x1 + hx, co.y1 + g, l);
    }
}

/**
 * @brief Undo has something to take back: against the board, a move of yours (not only the board's).
 * @return true if so
 */
static bool can_undo(void)
{
    if (!vs_board()) {
        return s_g.undo > 0;
    }
    for (int i = 0; i < s_g.undo; i++) {
        if (s_g.hist[i].turn == 0) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Draws the status line and Undo from the game.
 */
static void refresh(void)
{
    if (!s_board) {
        return;
    }
    const int r = mancala_result(&s_g), a = s_g.pos.pit[6], b = s_g.pos.pit[13];
    char text[64];
    if (is_sowing() && r < 0) {
        snprintf(text, sizeof(text), " ");
    } else if (r < 0) {
        const int who = mancala_turn(&s_g);
        bool feed = false;                      /* (Oware: the other row empty, a move must reach it) */
        for (int p = who ? 0 : 7, k = 0; s_rule == MANCALA_OWARE && k < MANCALA_PITS; k++) {
            feed |= s_g.pos.pit[p + k] != 0;
        }
        feed = s_rule == MANCALA_OWARE && !feed;
        const char *again = feed ? "Feed the empty row! " : s_again ? "Again! " : "";
        if (vs_board()) {
            snprintf(text, sizeof(text), "%s%s", who ? "The board is thinking ..." : again,
                     who ? "" : "Your turn: tap a pit of your row");
        } else {
            snprintf(text, sizeof(text), "%sPlayer %d's turn (the %s row)", again, who + 1, who ? "top" : "bottom");
        }
    } else if (r == 2) {
        snprintf(text, sizeof(text), "A draw, %d - %d", a, b);
    } else if (vs_board()) {
        snprintf(text, sizeof(text), r == 0 ? "You win, %d - %d!" : "The board wins, %d - %d", r ? b : a, r ? a : b);
    } else {
        snprintf(text, sizeof(text), "Player %d wins, %d - %d!", r + 1, r ? b : a, r ? a : b);
    }
    lv_label_set_text(s_status, text);
    for (int who = 0; who < 2; who++) {         /* the rows' names: the player to move's bright */
        const char *name = vs_board() ? (who ? "The board" : "You") : who ? "Player 2" : "Player 1";
        snprintf(text, sizeof(text), "%s  -  store on the %s", name, who ? "left" : "right");
        lv_label_set_text(s_row_text[who], text);
        const bool on = r < 0 && mancala_turn(&s_g) == who;
        lv_obj_set_style_text_color(s_row_text[who], on ? C_TEXT : C_MUTED, 0);
        lv_obj_set_style_opa(s_row[who], on || r >= 0 ? LV_OPA_COVER : LV_OPA_60, 0);
        if (is_avatars_ready() && s_face[who] >= 0) {
            lv_image_set_src(s_row_face[who], avatar_image(s_face[who]));
            lv_obj_remove_flag(s_row_face[who], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_row_face[who], LV_OBJ_FLAG_HIDDEN);   /* (the emoji not in the flash) */
        }
    }
    lv_obj_set_state(s_undo, LV_STATE_DISABLED, !can_undo() || is_sowing());
}

/**
 * @brief Shows the move being sown, picks up the board's move when it's ready (and THINK_MS has gone by), and
 *        starts the search when due.
 * @param[in] t  the timer
 */
static void poll(lv_timer_t *t)
{
    if (is_sowing()) {
        sow_step();
        return;
    }
    if (s_done && (esp_timer_get_time() - s_asked_us) / 1000 >= THINK_MS) {
        s_done = false;
        if (s_job_gen == s_gen && boards_turn()) {
            sow(s_ai_pit);
            return;
        }
    }
    think();
}

/**
 * @brief The board tapped: the pit under the finger sown, if it's one the player to move may sow.
 * @param[in] e  the event
 */
static void mc_board_cb(lv_event_t *e)
{
    if (is_sowing() || boards_turn() || mancala_result(&s_g) >= 0) {
        return;
    }
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_area_t a;
    lv_obj_get_coords(s_board, &a);
    const int x = p.x - a.x1, y = p.y - a.y1;
    const int col = (x - PITS_X) / PITCH;
    if (x < PITS_X || col >= MANCALA_PITS) {
        return;
    }
    const int pit = y >= BOARD_H / 2 ? col : 12 - col;
    if (is_mancala_playable(&s_g, pit)) {
        sow(pit);
    }
}

/**
 * @brief Undo: the last move taken back (against the board: back to your turn, its moves too).
 * @param[in] e  the event
 */
static void mc_undo_tap_cb(lv_event_t *e)
{
    if (is_sowing()) {
        return;
    }
    if (vs_board()) {
        bool any = false;
        mancala_t g = s_g;
        while (mancala_undo(&g)) {          /* back over the board's moves, then your last one */
            if (mancala_turn(&g) == 0) {
                any = true;
                break;
            }
        }
        if (!any) {
            return;
        }
        s_g = g;
    } else if (!mancala_undo(&s_g)) {
        return;
    }
    s_again = false;
    s_gen++;                                /* (a search running is for a position no longer there) */
    s_done = false;
    show_now();
    lv_obj_invalidate(s_board);
    refresh();
    think();
}

/**
 * @brief New game: the other player begins.
 * @param[in] e  the event
 */
static void mc_new_tap_cb(lv_event_t *e)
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
static void mc_mode_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 3 || (int)sel == s_mode) {
        return;
    }
    s_mode = (int)sel;
    s_started = false;                      /* (player 1 begins against a new opponent) */
    new_game();
    lv_obj_invalidate(s_board);
    refresh();
    think();
}

/** the rules' dropdown, in mancala_rule_t's order */
static const char RULE_OPTIONS[] = "Kalah, 4 seeds\nKalah, 6 seeds\nKalah, empty capture\nOware";

/** how each is played, under the board */
static const char *const RULE_HOW[MANCALA_RULES] = {
    "Sow a pit's seeds one by one, counter-clockwise. The last in your store: go again. The last in an empty pit of "
    "yours: take it and the pit opposite. When a row is empty, each side's seeds go to its store; the most wins.",
    "Kalah with six seeds a pit. Sow counter-clockwise; the last in your store: go again. The last in an empty pit "
    "of yours: take it and the pit opposite. When a row is empty, each side's seeds go to its store; the most wins.",
    "Sow counter-clockwise; the last in your store: go again. The last in an empty pit of yours: take it and the pit "
    "opposite, even an empty one. When a row is empty, each side's seeds go to its store; the most wins.",
    "Sow counter-clockwise, past the stores. The last seed making 2 or 3 in the other row takes it, and the pits "
    "before it while they hold 2 or 3 (not all of them). Leave the other row something to play. More than 24 wins.",
};
static lv_obj_t *s_how;                 /**< the rules under the board */

/**
 * @brief The rules' dropdown: a new game under them, player 1 first.
 * @param[in] e  the event
 */
static void mc_rule_cb(lv_event_t *e)
{
    const uint32_t sel = lv_dropdown_get_selected(lv_event_get_target_obj(e));
    if (sel >= MANCALA_RULES || (mancala_rule_t)sel == s_rule) {
        return;
    }
    s_rule = (mancala_rule_t)sel;
    s_started = false;
    new_game();
    lv_label_set_text_static(s_how, RULE_HOW[s_rule]);
    lv_obj_invalidate(s_board);
    refresh();
    think();
}

/**
 * @brief A player's row's name, over or under it: its emoji and its text, centred (refresh() fills them in).
 * @param[in] scr  the screen
 * @param[in] who  0: player 1 (under the board), 1: player 2 (over it)
 * @param[in] y  its middle
 */
static void row_label(lv_obj_t *scr, int who, int y)
{
    lv_obj_t *row = lv_obj_create(scr);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, FACE_PX + 4);
    lv_obj_set_pos(row, 0, y - (FACE_PX + 4) / 2);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *im = lv_image_create(row);
    lv_image_set_scale(im, 256 * FACE_PX / AVATAR_SIZE);
    lv_obj_set_size(im, FACE_PX, FACE_PX);
    lv_image_set_inner_align(im, LV_IMAGE_ALIGN_CENTER);
    lv_obj_add_flag(im, LV_OBJ_FLAG_HIDDEN);
    s_row[who] = row;
    s_row_face[who] = im;
    s_row_text[who] = make_label(row, &lv_font_montserrat_18, C_MUTED);
}

/* (documented in ui_mancala.h) */
void mancala_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_timer) {                          /* rebuilt on a theme change */
        lv_timer_delete(s_timer);
        s_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    if (s_face[0] < 0) {
        pick_faces();
    }
    if (is_sowing()) {
        show_now();
    }
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Mancala");
    lv_obj_set_pos(t, 150, 20);
    s_undo = make_btn(scr, 556, 10, 72, 52, SYMBOL_UNDO, &font_icons_24, mc_undo_tap_cb, NULL);
    lv_obj_set_style_text_opa(s_undo, LV_OPA_40, LV_STATE_DISABLED);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, mc_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, MODE_MAP, s_mode);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, mc_mode_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_status = make_label(scr, &lv_font_montserrat_22, C_TEXT);
    lv_obj_set_width(s_status, SCR_W);
    lv_obj_set_style_text_align(s_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_status, 0, 128);

    row_label(scr, 1, BOARD_Y - 19);
    row_label(scr, 0, BOARD_Y + BOARD_H + 22);

    s_board = lv_obj_create(scr);
    lv_obj_remove_style_all(s_board);
    lv_obj_set_size(s_board, BOARD_W, BOARD_H);
    lv_obj_set_pos(s_board, (SCR_W - BOARD_W) / 2, BOARD_Y);
    lv_obj_set_style_radius(s_board, 40, 0);
    lv_obj_set_style_bg_opa(s_board, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s_board, lv_color_hex(WOOD), 0);
    lv_obj_set_scrollable(s_board, false);
    lv_obj_set_clickable(s_board, true);
    lv_obj_add_event_cb(s_board, mc_board_cb, LV_EVENT_PRESSED, NULL);   /* (on the press: quick) */
    lv_obj_add_event_cb(s_board, mc_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);

    s_how = make_wrap_text(scr, &lv_font_montserrat_16, C_MUTED, RULE_HOW[s_rule]);
    lv_obj_set_width(s_how, SCR_W - 48);
    lv_obj_set_style_text_align(s_how, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_how, 24, BOARD_Y + BOARD_H + 52);

    lv_obj_t *dd = settings_dropdown(scr, RULE_OPTIONS, (uint32_t)s_rule, 250, mc_rule_cb);   /* the rules */
    lv_obj_set_align(dd, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(dd, 296, 10);

    s_timer = lv_timer_create(poll, POLL_MS, NULL);
    lv_timer_pause(s_timer);
    refresh();
}

/* (documented in ui_mancala.h) */
void mancala_ui_set_shown(bool shown)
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

/* (documented in ui_mancala.h) */
bool is_mancala_in_progress(void)
{
    return s_started && s_g.moves > 0 && mancala_result(&s_g) < 0;
}

/* (documented in ui_mancala.h) */
void mancala_ui_dump(games_dump_fn out)
{
    const int r = mancala_result(&s_g);
    static const char *const RULE_NAME[MANCALA_RULES] = {"kalah4", "kalah6", "kalah_empty", "oware"};
    out("MINI mancala rule=%s mode=%s turn=%d result=%s store=%d:%d moves=%u last=%d again=%d busy=%d think=%d\n",
        RULE_NAME[s_rule], games_mode_name(s_mode), mancala_turn(&s_g) + 1, r < 0 ? "going" : r == 2 ? "draw" : r ? "2" : "1",
        s_g.pos.pit[6], s_g.pos.pit[13], (unsigned)s_g.moves, s_g.last, s_again, is_sowing() || s_busy || boards_turn(), s_think_ms);
    char line[48];
    int k = 0;
    for (int c = 0; c < MANCALA_PITS; c++) {        /* the top row as shown: pits 12 .. 7 */
        k += snprintf(line + k, sizeof(line) - (size_t)k, c ? " %d" : "%d", s_g.pos.pit[12 - c]);
    }
    out("ROW %s\n", line);
    k = 0;
    for (int c = 0; c < MANCALA_PITS; c++) {        /* the bottom row: pits 0 .. 5 */
        k += snprintf(line + k, sizeof(line) - (size_t)k, c ? " %d" : "%d", s_g.pos.pit[c]);
    }
    out("ROW %s\n", line);
    lv_area_t a;
    lv_obj_get_coords(s_board, &a);
    out("TAP %d %d %d %d\n", a.x1 + PITS_X + PITCH / 2, a.y1 + TOP_Y, PITCH, BOT_Y - TOP_Y);
}
