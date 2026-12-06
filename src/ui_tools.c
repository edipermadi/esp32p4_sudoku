/**
 * @file ui_tools.c
 * @ingroup ui_tools
 * @brief The Tools screen: a card per tool, two across, in a list that scrolls (as the Games screen's).
 */
#include "ui_tools.h"
#include "ui_internal.h"

#define CARD_W ((SCR_W - 36) / 2)       /**< a card's width: two across */
#define CARD_H 128                      /**< its height */
#define LIST_Y 72                       /**< the cards' list's top (it scrolls) */
#define ICON   42                       /**< an icon's side */

/**
 * @brief A tool's card (two across): an icon at the top left, its name beside it, a line under them.
 * @param[in] list  the cards' list
 * @param[in] k  which card, 0.. (left to right, top to bottom)
 * @param[in] name  the tool's name
 * @param[in] what  what it does
 * @param[in] cb  a tap
 * @return the card
 */
static lv_obj_t *card(lv_obj_t *list, int k, const char *name, const char *what, lv_event_cb_t cb)
{
    lv_obj_t *b = make_btn(list, 12 + (k % 2) * (CARD_W + 12), 80 - LIST_Y + (k / 2) * (CARD_H + 10), CARD_W, CARD_H,
                           NULL, NULL, cb, NULL);
    lv_obj_t *n = make_label(b, &lv_font_montserrat_24, C_TEXT);
    lv_label_set_text(n, name);
    lv_obj_set_width(n, CARD_W - 84);
    lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(n, LV_ALIGN_TOP_LEFT, 68, 14);
    lv_obj_t *sub = make_label(b, &lv_font_montserrat_16, C_MUTED);
    lv_label_set_text(sub, what);
    lv_obj_set_width(sub, CARD_W - 28);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(sub, LV_ALIGN_TOP_LEFT, 14, 78);
    return b;
}

/**
 * @brief An icon's dark tile at a card's top left.
 * @param[in] b  the card
 * @return the tile
 */
static lv_obj_t *icon_tile(lv_obj_t *b)
{
    lv_obj_t *d = lv_obj_create(b);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, ICON, ICON);
    lv_obj_align(d, LV_ALIGN_TOP_LEFT, 14, 14);
    lv_obj_set_style_radius(d, 8, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, lv_color_hex(0x0B0E14), 0);
    lv_obj_set_scrollable(d, false);
    lv_obj_set_clickable(d, false);
    return d;
}

/**
 * @brief A small box in an icon.
 * @param[in] d  the icon
 * @param[in] x  its left in it
 * @param[in] y  its top
 * @param[in] w  width
 * @param[in] h  height
 * @param[in] rgb  its colour, 0xRRGGBB
 */
static void icon_box(lv_obj_t *d, int x, int y, int w, int h, uint32_t rgb)
{
    lv_obj_t *o = lv_obj_create(d);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(rgb), 0);
    lv_obj_set_clickable(o, false);
}

/**
 * @brief The spectrum analyzer's icon: a tile with bars rising to the middle, in the waterfall's colours.
 * @param[in] b  the card
 */
static void spectrum_icon(lv_obj_t *b)
{
    lv_obj_t *d = icon_tile(b);
    static const uint8_t H[6] = {10, 18, 30, 24, 14, 8};
    static const uint32_t C[6] = {0x3A2AA0, 0x7A1FA2, 0xF4801F, 0xFFD93A, 0xD7263D, 0x7A1FA2};
    for (int i = 0; i < 6; i++) {
        icon_box(d, 6 + i * 5, 42 - 5 - H[i], 4, H[i], C[i]);
    }
}

/**
 * @brief The note spectrum's icon: three bars (a chord's notes) over a strip of piano keys, two of them lit.
 * @param[in] b  the card
 */
static void notes_icon(lv_obj_t *b)
{
    lv_obj_t *d = icon_tile(b);
    static const uint8_t KEY[7] = {0, 1, 0, 1, 0, 0, 1};     /* (black keys) */
    for (int i = 0; i < 7; i++) {
        bool lit = i == 0 || i == 4;
        icon_box(d, 4 + i * 5, 30, 4, 8, lit ? 0xF4801F : KEY[i] ? 0x2A2E36 : 0xE6E8EC);
    }
    icon_box(d, 4, 12, 4, 16, 0xFFD93A);                  /* the chord's notes above their keys */
    icon_box(d, 14, 18, 4, 10, 0xD7263D);
    icon_box(d, 24, 8, 4, 20, 0xF4801F);
}

/* (documented in ui_tools.h) */
void tools_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, const tools_ui_cbs_t *cbs)
{
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Tools");
    lv_obj_set_pos(t, 150, 20);
    lv_obj_t *list = lv_obj_create(scr);     /* the cards, scrolling under the title */
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, SCR_W, SCR_W - LIST_Y);    /* (the screen is square) */
    lv_obj_set_pos(list, 0, LIST_Y);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);

    spectrum_icon(card(list, 0, "Spectrum analyzer", "What the microphones hear, by frequency: bars or a waterfall",
                       cbs->spectrum));
    notes_icon(card(list, 1, "Note spectrum", "Each note's level, A2 to C8: the notes in a chord", cbs->notes));
}
