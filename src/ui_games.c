/**
 * @file ui_games.c
 * @ingroup ui_games
 * @brief The Games screen: a card per mini game.
 */
#include "ui_games.h"
#include "ui_internal.h"
#include "ui_four.h"

static lv_obj_t *s_four_sub;            /**< Four in a row's card's second line */

/**
 * @brief A disc drawn on a card (its icon: a red and a yellow one, overlapping).
 * @param[in] parent  the card
 * @param[in] x  where
 * @param[in] color  its colour
 */
static void card_disc(lv_obj_t *parent, int x, lv_color_t color)
{
    lv_obj_t *d = lv_obj_create(parent);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 44, 44);
    lv_obj_align(d, LV_ALIGN_LEFT_MID, x, 0);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, color, 0);
    lv_obj_set_style_border_width(d, 3, 0);
    lv_obj_set_style_border_color(d, C_CARD, 0);
    lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
}

/* (documented in ui_games.h) */
void games_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, lv_event_cb_t four_cb)
{
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Games");
    lv_obj_set_pos(t, 150, 20);

    lv_obj_t *b = make_btn(scr, 12, 84, SCR_W - 24, 110, NULL, NULL, four_cb, NULL);
    card_disc(b, 14, C_RED);
    card_disc(b, 44, lv_color_hex(0xF5C518));
    lv_obj_t *n = make_label(b, &lv_font_montserrat_24, C_TEXT);
    lv_label_set_text(n, "Four in a row");
    lv_obj_align(n, LV_ALIGN_LEFT_MID, 116, -16);
    s_four_sub = make_label(b, &lv_font_montserrat_16, C_MUTED);
    lv_obj_align(s_four_sub, LV_ALIGN_LEFT_MID, 116, 18);
    lv_obj_t *go = make_label(b, &lv_font_montserrat_24, C_MUTED);
    lv_label_set_text(go, LV_SYMBOL_RIGHT);
    lv_obj_align(go, LV_ALIGN_RIGHT_MID, -16, 0);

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
                          : "Two players, or against the board: Easy, Medium or Hard");
    }
}
