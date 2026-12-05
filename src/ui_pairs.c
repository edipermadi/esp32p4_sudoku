/**
 * @file ui_pairs.c
 * @ingroup ui_pairs
 * @brief The Pairs screen: the cards (emoji faces from the avatars), turning them over, the size tabs, one
 *        or two players.
 */
#include "ui_pairs.h"
#include "ui_internal.h"
#include "pairs_core.h"
#include "avatar_store.h"
#include "esp_random.h"

/* this file's own functions, in any order */
static void pr_card_cb(lv_event_t *e);
static void pr_players_cb(lv_event_t *e);
static void pr_new_tap_cb(lv_event_t *e);
static void pr_level_cb(lv_event_t *e);
static void pr_refresh(void);
static void build_cards(void);

#define AREA_Y   166                    /**< the cards' top */
#define AREA_W   696                    /**< the room they have */
#define AREA_H   542
#define GAP      8                      /**< between cards */
#define FLIP_MS  220                    /**< a card turning over */
#define MISS_MS  1100                   /**< two that differ stay up this long */
#define P1_COLOR 0xF08C2E               /**< player 1's matches' edge */
#define P2_COLOR 0x8E6BD8               /**< player 2's */

/** the size tabs */
static const char *const LEVEL_MAP[] = {"4 x 4", "5 x 4", "6 x 5", "8 x 6", "10 x 6", "10 x 7", ""};

/** @brief A theme: an emoji group (avatars.c) and what the status line calls it. */
typedef struct {
    int group;                          /**< the avatar group */
    const char *name;                   /**< "Animals" */
} theme_t;

/** the themes, taken in turn: each game's faces are one group's emoji */
static const theme_t THEME[] = {{2, "Animals"}, {3, "Food"}, {0, "Faces"}, {5, "Activities"}, {4, "Travel"}};
#define THEMES ((int)(sizeof(THEME) / sizeof(THEME[0])))   /**< how many */

/** the faces without the emoji in the flash: symbols (lv_font_montserrat_28 has them), each its own colour (and
 *  for the bigger grids' 24..35 pairs, faces 15..29 and 30..44 are the symbols again, their colours shifted by 7
 *  and 14) */
static const char *const SYM[15] = {
    LV_SYMBOL_HOME, LV_SYMBOL_AUDIO, LV_SYMBOL_VIDEO, LV_SYMBOL_BELL, LV_SYMBOL_GPS, LV_SYMBOL_IMAGE,
    LV_SYMBOL_CHARGE, LV_SYMBOL_WIFI, LV_SYMBOL_SETTINGS, LV_SYMBOL_EYE_OPEN, LV_SYMBOL_TRASH, LV_SYMBOL_EDIT,
    LV_SYMBOL_SHUFFLE, LV_SYMBOL_DRIVE, LV_SYMBOL_CALL,
};
static const uint32_t SYM_COLOR[15] = {
    0xE53935, 0x1E88E5, 0x43A047, 0xFB8C00, 0x8E24AA, 0x00ACC1, 0xFDD835, 0x6D4C41, 0x546E7A, 0xD81B60,
    0x3949AB, 0x7CB342, 0xF4511E, 0x00897B, 0x5E35B1,
};

/* the game: kept across a theme change's rebuild and while the screen is left, not at power off */
static pairs_t s_g;                     /**< the game */
static bool s_started;                  /**< s_g is set up */
static int s_level;                     /**< the size: a pairs_level_t */
static int s_players = 1;               /**< 1 or 2 */
static int s_theme;                     /**< THEME[] of this game */
static bool s_emoji;                    /**< this game's faces are emoji (else symbols) */

/* the screen */
static lv_obj_t *s_scr;                 /**< the screen */
static lv_obj_t *s_area;                /**< the cards' parent */
static lv_obj_t *s_card[PAIRS_MAX];     /**< the cards */
static lv_obj_t *s_face[PAIRS_MAX];     /**< their faces: an emoji image or a symbol label */
static lv_obj_t *s_back[PAIRS_MAX];     /**< their backs' "?" */
static int s_card_w;                    /**< a card's width (the turning animation), px */
static int s_card_x[PAIRS_MAX];         /**< each card's x when flat */
static lv_obj_t *s_status;              /**< "Animals - moves 7 - pairs 3 of 8" ... */
static lv_obj_t *s_turn_dot;            /**< whose turn (two players) */
static lv_obj_t *s_players_btn;         /**< one or two players */
static lv_obj_t *s_tabs;                /**< the size tabs */
static lv_timer_t *s_miss_timer;        /**< turns two that differ back */

/**
 * @brief A player's colour.
 * @param[in] p  0 or 1
 * @return it
 */
static lv_color_t pr_player_color(int p)
{
    return lv_color_hex(p ? P2_COLOR : P1_COLOR);
}

/**
 * @brief A new deal at s_level, s_players, the next theme.
 */
static void new_game(void)
{
    s_theme = s_started ? (s_theme + 1) % THEMES : 0;
    s_emoji = is_avatars_ready();
    const int g = THEME[s_theme].group;
    const int pool = s_emoji ? (g + 1 < AVATAR_GROUPS ? avatar_group_first(g + 1) : AVATAR_COUNT) - avatar_group_first(g)
                     : 45;
    pairs_init(&s_g, (pairs_level_t)s_level, s_players, pool, esp_random());
    s_started = true;
    if (s_miss_timer) {
        lv_timer_pause(s_miss_timer);
    }
}

/**
 * @brief Shows a card's face or back (flat, no animation), and its edge.
 * @param[in] i  the card
 * @param[in] up  face up
 */
static void show_side(int i, bool up)
{
    lv_obj_t *c = s_card[i];
    lv_obj_set_style_bg_color(c, up ? C_CARD : C_ACCENT, 0);
    lv_obj_set_hidden(s_face[i], !up);
    lv_obj_set_hidden(s_back[i], up);
    const int who = s_g.owner[i];
    lv_obj_set_style_border_width(c, who >= 0 ? 4 : 0, 0);
    lv_obj_set_style_border_color(c, s_g.players == 2 ? pr_player_color(who) : C_GREEN, 0);
}

/**
 * @brief A card turning over: narrower to nothing, then wider again showing the other side.
 * @param[in] obj  the card (user data: its number)
 * @param[in] v  -w..w: below 0 the side it had, above it the side it has now
 */
static void turn_exec_cb(void *obj, int32_t v)
{
    lv_obj_t *c = (lv_obj_t *)obj;
    const int i = (int)(intptr_t)lv_obj_get_user_data(c);
    const int w = v < 0 ? -v : v;
    lv_obj_set_width(c, w > 2 ? w : 2);
    lv_obj_set_x(c, s_card_x[i] + (s_card_w - w) / 2);
    const bool up = is_pairs_up(&s_g, i);
    show_side(i, v < 0 ? !up : up);
}

/**
 * @brief Turns a card over (its new side is the game's).
 * @param[in] i  the card
 */
static void turn_card(int i)
{
    lv_anim_delete(s_card[i], turn_exec_cb);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_card[i]);
    lv_anim_set_exec_cb(&a, turn_exec_cb);
    lv_anim_set_values(&a, -s_card_w, s_card_w);
    lv_anim_set_duration(&a, FLIP_MS);
    lv_anim_start(&a);
}

/**
 * @brief Two that differ: back down (the timer, or the screen left).
 * @param[in] t  the timer
 */
static void miss_cb(lv_timer_t *t)
{
    lv_timer_pause(s_miss_timer);
    const int a = s_g.up[0], b = s_g.up[1];
    if (pairs_hide(&s_g)) {
        turn_card(a);
        turn_card(b);
    }
    pr_refresh();
}

/**
 * @brief The status line, the turn's dot and the players button from the game.
 */
static void pr_refresh(void)
{
    if (!s_area) {
        return;
    }
    const int pairs = pairs_cards(&s_g) / 2;
    char text[96];
    if (s_g.players == 1) {
        if (is_pairs_done(&s_g)) {
            snprintf(text, sizeof(text), "All %d pairs in %u moves!", pairs, (unsigned)s_g.moves);
        } else {
            snprintf(text, sizeof(text), "%s  -  moves %u  -  pairs %u of %d", s_emoji ? THEME[s_theme].name : "Symbols",
                     (unsigned)s_g.moves, (unsigned)s_g.found, pairs);
        }
    } else if (is_pairs_done(&s_g)) {
        const int w = pairs_winner(&s_g);
        if (w == 2) {
            snprintf(text, sizeof(text), "A draw, %u - %u", s_g.score[0], s_g.score[1]);
        } else {
            snprintf(text, sizeof(text), "Player %d wins, %u - %u!", w + 1, s_g.score[w], s_g.score[w ^ 1]);
        }
    } else {
        snprintf(text, sizeof(text), "Player %d's turn  -  %u : %u", s_g.turn + 1, s_g.score[0], s_g.score[1]);
    }
    lv_label_set_text(s_status, text);
    const bool dot = s_g.players == 2 && (!is_pairs_done(&s_g) || pairs_winner(&s_g) < 2);
    lv_obj_set_hidden(s_turn_dot, !dot);
    lv_obj_set_style_bg_color(s_turn_dot, pr_player_color(is_pairs_done(&s_g) ? pairs_winner(&s_g) : s_g.turn), 0);
    lv_label_set_text(lv_obj_get_child(s_players_btn, 0), s_players == 2 ? SYMBOL_USER " 2" : SYMBOL_USER " 1");
}

/**
 * @brief A card tapped: turned over (two that differ, still up, turn back first).
 * @param[in] e  the event (user data: the card)
 */
static void pr_card_cb(lv_event_t *e)
{
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    const int a = s_g.up[0], b = s_g.up[1];     /* (a miss still up: it turns back) */
    const pairs_flip_t r = pairs_flip(&s_g, i);
    if (r == PAIRS_NONE) {
        return;
    }
    if (b >= 0) {
        lv_timer_pause(s_miss_timer);
        turn_card(a);
        turn_card(b);
    }
    turn_card(i);
    if (r == PAIRS_MATCH) {
        sfx_play(is_pairs_done(&s_g) ? SFX_SOLVED : SFX_UNIT_DONE);
        const int other = s_g.face[i];
        for (int k = 0; k < pairs_cards(&s_g); k++) {
            if (k != i && s_g.face[k] == other) {
                show_side(k, true);         /* (its edge: who matched it) */
            }
        }
    } else if (r == PAIRS_MISS) {
        lv_timer_reset(s_miss_timer);
        lv_timer_resume(s_miss_timer);
    }
    pr_refresh();
}

/**
 * @brief The players button: one player or two, a new deal.
 * @param[in] e  the event
 */
static void pr_players_cb(lv_event_t *e)
{
    s_players = s_players == 2 ? 1 : 2;
    new_game();
    build_cards();
    pr_refresh();
}

/**
 * @brief New game: a new deal, the next theme.
 * @param[in] e  the event
 */
static void pr_new_tap_cb(lv_event_t *e)
{
    new_game();
    build_cards();
    pr_refresh();
}

/**
 * @brief A size tab: a new deal of that size.
 * @param[in] e  the event (the tabs' button matrix)
 */
static void pr_level_cb(lv_event_t *e)
{
    const uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel > 5 || (int)sel == s_level) {
        return;
    }
    s_level = (int)sel;
    new_game();
    build_cards();
    pr_refresh();
}

/**
 * @brief (Re)builds the cards for s_g's size and faces.
 */
static void build_cards(void)
{
    if (s_area) {
        lv_obj_delete(s_area);
    }
    const int cols = s_g.cols, rows = s_g.rows, n = pairs_cards(&s_g);
    int pitch = AREA_W / cols;
    pitch = AREA_H / rows < pitch ? AREA_H / rows : pitch;
    s_card_w = pitch - GAP;
    s_area = lv_obj_create(s_scr);
    lv_obj_remove_style_all(s_area);
    lv_obj_set_size(s_area, cols * pitch, rows * pitch);
    lv_obj_set_pos(s_area, (SCR_W - cols * pitch + GAP) / 2, AREA_Y);   /* (centred: the gap is on the right) */
    lv_obj_set_scrollable(s_area, false);
    const int g = THEME[s_theme].group;
    const uint32_t scale = s_card_w >= 120 ? 640 : s_card_w >= 95 ? 512 : s_card_w >= 75 ? 448 : 384;   /* 36 px emoji: 2.5x .. 1.5x */
    for (int i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_create(s_area);
        s_card[i] = c;
        lv_obj_remove_style_all(c);
        lv_obj_set_user_data(c, (void *)(intptr_t)i);
        s_card_x[i] = (i % cols) * pitch;
        lv_obj_set_size(c, s_card_w, s_card_w);
        lv_obj_set_pos(c, s_card_x[i], (i / cols) * pitch);
        lv_obj_set_style_radius(c, 12, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_clip_corner(c, true, 0);
        lv_obj_set_scrollable(c, false);
        lv_obj_set_clickable(c, true);
        lv_obj_add_event_cb(c, pr_card_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        if (s_emoji) {
            lv_obj_t *im = lv_image_create(c);
            lv_image_set_src(im, avatar_image(avatar_group_first(g) + s_g.face[i]));
            lv_image_set_scale(im, scale);
            lv_obj_center(im);
            s_face[i] = im;
        } else {
            const int f = s_g.face[i];
            lv_obj_t *l = make_label(c, &lv_font_montserrat_28, lv_color_hex(SYM_COLOR[(f + f / 15 * 7) % 15]));
            lv_label_set_text(l, SYM[f % 15]);
            lv_obj_center(l);
            s_face[i] = l;
        }
        lv_obj_remove_flag(s_face[i], LV_OBJ_FLAG_CLICKABLE);
        s_back[i] = make_label(c, &lv_font_montserrat_28, lv_color_white());
        lv_label_set_text(s_back[i], "?");
        lv_obj_set_style_text_opa(s_back[i], LV_OPA_50, 0);
        lv_obj_center(s_back[i]);
        show_side(i, is_pairs_up(&s_g, i));
    }
}

/* (documented in ui_pairs.h) */
void pairs_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb)
{
    if (s_miss_timer) {                     /* rebuilt on a theme change */
        lv_timer_delete(s_miss_timer);
        s_miss_timer = NULL;
    }
    if (!s_started) {
        new_game();
    }
    s_scr = scr;
    s_area = NULL;
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Pairs");
    lv_obj_set_pos(t, 150, 20);
    s_players_btn = make_btn(scr, 536, 10, 92, 52, SYMBOL_USER " 1", &font_icons_24, pr_players_cb, NULL);
    make_btn(scr, 636, 10, 72, 52, LV_SYMBOL_REFRESH, &lv_font_montserrat_24, pr_new_tap_cb, NULL);   /* New game */

    s_tabs = make_tab_strip(scr, LEVEL_MAP, s_level);
    lv_obj_set_style_margin_top(s_tabs, 0, 0);
    lv_obj_set_size(s_tabs, SCR_W - 24, 44);
    lv_obj_set_pos(s_tabs, 12, 72);
    lv_obj_add_event_cb(s_tabs, pr_level_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *row = lv_obj_create(scr);     /* whose turn and the status, centred */
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, SCR_W, 32);
    lv_obj_set_pos(row, 0, 126);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 12, 0);
    s_turn_dot = lv_obj_create(row);
    lv_obj_remove_style_all(s_turn_dot);
    lv_obj_set_size(s_turn_dot, 22, 22);
    lv_obj_set_style_radius(s_turn_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(s_turn_dot, LV_OPA_COVER, 0);
    s_status = make_label(row, &lv_font_montserrat_22, C_TEXT);

    s_miss_timer = lv_timer_create(miss_cb, MISS_MS, NULL);
    lv_timer_pause(s_miss_timer);
    build_cards();
    pr_refresh();
}

/* (documented in ui_pairs.h) */
void pairs_ui_set_shown(bool shown)
{
    if (!shown && s_miss_timer && s_g.up[1] >= 0) {
        miss_cb(s_miss_timer);              /* (back down now: no peeking after a while away) */
    }
}

/* (documented in ui_pairs.h) */
bool is_pairs_in_progress(void)
{
    return s_started && (s_g.moves > 0 || s_g.up[0] >= 0) && !is_pairs_done(&s_g);
}

/* (documented in ui_pairs.h) */
void pairs_ui_dump(games_dump_fn out)
{
    const int cards = pairs_cards(&s_g);
    const bool miss = s_g.up[0] >= 0 && s_g.up[1] >= 0 && s_g.face[s_g.up[0]] != s_g.face[s_g.up[1]];
    out("MINI pairs cols=%d rows=%d players=%d turn=%d moves=%u found=%d/%d score=%d:%d done=%d miss=%d\n", s_g.cols,
        s_g.rows, s_g.players, s_g.turn + 1, (unsigned)s_g.moves, s_g.found, cards / 2, s_g.score[0], s_g.score[1],
        is_pairs_done(&s_g), miss);
    for (int row = 0; row < s_g.rows; row++) {
        char line[PAIRS_MAX * 5];
        int k = 0;
        for (int c = 0; c < s_g.cols; c++) {
            const int i = row * s_g.cols + c;
            if (!is_pairs_up(&s_g, i)) {
                k += snprintf(line + k, sizeof(line) - (size_t)k, c ? " ?" : "?");
            } else {
                k += snprintf(line + k, sizeof(line) - (size_t)k, "%s%d%s", c ? " " : "", s_g.face[i],
                              s_g.owner[i] >= 0 ? "*" : "");
            }
        }
        out("ROW %s\n", line);
    }
    games_dump_tap(out, s_card[0], s_g.cols > 1 ? s_card[1] : NULL, s_g.rows > 1 ? s_card[s_g.cols] : NULL);
}
