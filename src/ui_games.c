/**
 * @file ui_games.c
 * @ingroup ui_games
 * @brief The Games screen: a card per mini game.
 */
#include "ui_games.h"
#include "ui_internal.h"
#include "ui_four.h"
#include "ui_reversi.h"
#include "ui_mines.h"
#include "ui_pairs.h"
#include "avatar_store.h"

static lv_obj_t *s_four_sub;            /**< Four in a row's card's second line */
static lv_obj_t *s_reversi_sub;         /**< Reversi's */
static lv_obj_t *s_mines_sub;           /**< Mines' */
static lv_obj_t *s_pairs_sub;           /**< Pairs' */

/**
 * @brief A disc drawn on a card (its icon: a red and a yellow one, overlapping).
 * @param[in] parent  the card
 * @param[in] x  where
 * @param[in] color  its colour
 * @param[in] ring  its edge's colour
 */
static void card_disc(lv_obj_t *parent, int x, lv_color_t color, lv_color_t ring)
{
    lv_obj_t *d = lv_obj_create(parent);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 44, 44);
    lv_obj_align(d, LV_ALIGN_LEFT_MID, x, 0);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, color, 0);
    lv_obj_set_style_border_width(d, 3, 0);
    lv_obj_set_style_border_color(d, ring, 0);
    lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
}

/**
 * @brief A game's card: its icon (two discs), name, a line under it and an arrow.
 * @param[in] scr  the screen
 * @param[in] y  its top
 * @param[in] name  the game's name
 * @param[in] c0  the first disc's colour
 * @param[in] c1  the second's
 * @param[in] ring  the discs' edges
 * @param[in] cb  a tap
 * @return the line under the name (games_ui_refresh() sets it)
 */
static lv_obj_t *card(lv_obj_t *scr, int y, const char *name, lv_color_t c0, lv_color_t c1, lv_color_t ring,
                      lv_event_cb_t cb)
{
    lv_obj_t *b = make_btn(scr, 12, y, SCR_W - 24, 110, NULL, NULL, cb, NULL);
    card_disc(b, 14, c0, ring);
    card_disc(b, 44, c1, ring);
    lv_obj_t *n = make_label(b, &lv_font_montserrat_24, C_TEXT);
    lv_label_set_text(n, name);
    lv_obj_align(n, LV_ALIGN_LEFT_MID, 116, -16);
    lv_obj_t *sub = make_label(b, &lv_font_montserrat_16, C_MUTED);
    lv_obj_set_width(sub, SCR_W - 24 - 116 - 56);   /* (clear of the arrow) */
    lv_label_set_long_mode(sub, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(sub, LV_ALIGN_LEFT_MID, 116, 18);
    lv_obj_t *go = make_label(b, &lv_font_montserrat_24, C_MUTED);
    lv_label_set_text(go, LV_SYMBOL_RIGHT);
    lv_obj_align(go, LV_ALIGN_RIGHT_MID, -16, 0);
    return sub;
}

/* (documented in ui_games.h) */
void games_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, lv_event_cb_t four_cb, lv_event_cb_t reversi_cb,
                     lv_event_cb_t mines_cb, lv_event_cb_t pairs_cb)
{
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Games");
    lv_obj_set_pos(t, 150, 20);

    s_four_sub = card(scr, 84, "Four in a row", C_RED, lv_color_hex(0xF5C518), C_CARD, four_cb);
    s_reversi_sub = card(scr, 206, "Reversi", lv_color_hex(0x202020), lv_color_hex(0xF4F4F4),
                         lv_color_hex(0x2E8B57), reversi_cb);
    s_mines_sub = card(scr, 328, "Mines", C_ACCENT, C_ACCENT, C_CARD, mines_cb);
    lv_obj_t *mb = lv_obj_get_parent(s_mines_sub);          /* its icon: a tile with a flag, a tile with a bomb */
    for (int i = 0; i < 2; i++) {
        lv_obj_t *ic = make_label(lv_obj_get_child(mb, i), &font_icons_24, lv_color_white());
        lv_label_set_text(ic, i ? SYMBOL_BOMB : SYMBOL_FLAG);
        lv_obj_center(ic);
        lv_obj_t *tile = lv_obj_get_child(mb, i);
        lv_obj_set_scrollable(tile, false);
        lv_obj_set_style_radius(tile, 8, 0);
        lv_obj_set_style_border_width(tile, 0, 0);
        lv_obj_set_size(tile, 40, 40);
        lv_obj_align(tile, LV_ALIGN_LEFT_MID, 14 + i * 46, 0);   /* side by side, not overlapping as discs do */
    }
    s_pairs_sub = card(scr, 450, "Pairs", C_ACCENT, C_CARD2, C_CARD, pairs_cb);
    lv_obj_t *pb = lv_obj_get_parent(s_pairs_sub);          /* its icon: a card face down, one face up */
    for (int i = 0; i < 2; i++) {
        lv_obj_t *tile = lv_obj_get_child(pb, i);
        lv_obj_set_scrollable(tile, false);
        lv_obj_set_style_radius(tile, 8, 0);
        lv_obj_set_style_border_width(tile, 0, 0);
        lv_obj_set_size(tile, 40, 40);
        lv_obj_align(tile, LV_ALIGN_LEFT_MID, 14 + i * 46, 0);
    }
    lv_obj_t *q = make_label(lv_obj_get_child(pb, 0), &lv_font_montserrat_24, lv_color_white());
    lv_label_set_text(q, "?");
    lv_obj_center(q);
    if (is_avatars_ready()) {
        lv_obj_t *im = lv_image_create(lv_obj_get_child(pb, 1));
        lv_image_set_src(im, avatar_image(avatar_group_first(2)));   /* (the animals' first) */
        lv_obj_center(im);
    }

    lv_obj_t *foot = make_wrap_text(scr, &lv_font_montserrat_16, C_MUTED,
                                    "Just for fun: nothing is kept, no statistics or trophies. A game left half-played "
                                    "waits until the board is switched off.");
    lv_obj_set_width(foot, SCR_W - 48);
    lv_obj_set_style_text_align(foot, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(foot, LV_ALIGN_BOTTOM_MID, 0, -24);
    games_ui_refresh();
}

/* (documented in ui_games.h) */
void games_ui_refresh(void)
{
    if (s_four_sub) {
        lv_label_set_text(s_four_sub, is_four_in_progress()
                          ? "A game in progress: tap to carry on"
                          : "Four in a line wins: two players, or against the board");
    }
    if (s_pairs_sub) {
        lv_label_set_text(s_pairs_sub, is_pairs_in_progress()
                          ? "A game in progress: tap to carry on"
                          : "Find the matching emoji: alone, or two taking turns");
    }
    if (s_mines_sub) {
        lv_label_set_text(s_mines_sub, is_mines_in_progress()
                          ? "A game in progress: tap to carry on"
                          : "Clear the grid without a guess: Easy, Medium, Hard");
    }
    if (s_reversi_sub) {
        lv_label_set_text(s_reversi_sub, is_reversi_in_progress()
                          ? "A game in progress: tap to carry on"
                          : "Trap discs to flip them: two players, or against the board");
    }
}
