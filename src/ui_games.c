/**
 * @file ui_games.c
 * @ingroup ui_games
 * @brief The Games screen: a card per mini game, two across, in a list that scrolls.
 */
#include "ui_games.h"
#include "ui_internal.h"
#include "ui_four.h"
#include "ui_reversi.h"
#include "ui_mines.h"
#include "ui_pairs.h"
#include "ui_nono.h"
#include "ui_dots.h"
#include "ui_slide.h"
#include "ui_lights.h"
#include "ui_five.h"
#include "ui_mancala.h"
#include "ui_checkers.h"
#include "ui_sea.h"
#include "ui_morris.h"
#include "ui_peg.h"
#include "avatar_store.h"

static lv_obj_t *s_four_sub;            /**< Four in a row's card's second line */
static lv_obj_t *s_reversi_sub;         /**< Reversi's */
static lv_obj_t *s_mines_sub;           /**< Mines' */
static lv_obj_t *s_pairs_sub;           /**< Pairs' */
static lv_obj_t *s_nono_sub;            /**< Nonogram's */
static lv_obj_t *s_dots_sub;            /**< Dots and Boxes' */
static lv_obj_t *s_slide_sub;           /**< Sliding tiles' */
static lv_obj_t *s_lights_sub;          /**< Lights Out's */
static lv_obj_t *s_five_sub;            /**< Five in a row's */
static lv_obj_t *s_mancala_sub;         /**< Mancala's */
static lv_obj_t *s_checkers_sub;        /**< Checkers' */
static lv_obj_t *s_sea_sub;             /**< Sea battle's */
static lv_obj_t *s_morris_sub;          /**< Morris' */
static lv_obj_t *s_peg_sub;             /**< Peg solitaire's */

#define CARD_W ((SCR_W - 36) / 2)       /**< a card's width: two across */
#define CARD_H 128                      /**< its height */
#define LIST_Y 72                       /**< the cards' list's top (it scrolls) */
#define GAMES  14                       /**< the cards */
#define ICON   42                       /**< an icon's side */

/**
 * @brief One of a card's two icons: a disc (overlapping the other) or a tile (beside it).
 * @param[in] card  the card
 * @param[in] i  0 the first, 1 the second
 * @param[in] color  its colour
 * @param[in] is_disc  round, with an edge (else a rounded square)
 * @param[in] ring  a disc's edge colour
 * @return the icon (its own label or image can go in it)
 */
static lv_obj_t *card_icon(lv_obj_t *card, int i, lv_color_t color, bool is_disc, lv_color_t ring)
{
    lv_obj_t *d = lv_obj_create(card);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, ICON, ICON);
    lv_obj_align(d, LV_ALIGN_TOP_LEFT, 14 + i * (is_disc ? 30 : ICON + 6), 14);
    lv_obj_set_style_radius(d, is_disc ? LV_RADIUS_CIRCLE : 8, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(d, color, 0);
    lv_obj_set_style_border_width(d, is_disc ? 3 : 0, 0);
    lv_obj_set_style_border_color(d, ring, 0);
    lv_obj_set_scrollable(d, false);
    lv_obj_remove_flag(d, LV_OBJ_FLAG_CLICKABLE);
    return d;
}

/**
 * @brief A text centred in an icon.
 * @param[in] icon  the icon
 * @param[in] font  its font
 * @param[in] text  the text
 * @param[in] color  its colour
 */
static void icon_text(lv_obj_t *icon, const lv_font_t *font, const char *text, lv_color_t color)
{
    lv_obj_t *l = make_label(icon, font, color);
    lv_label_set_text(l, text);
    lv_obj_center(l);
}

/**
 * @brief A game's card (two across): its icon at the top left (card_icon()), its name beside it, two lines
 *        under them.
 * @param[in] list  the cards' list
 * @param[in] k  which card, 0.. (left to right, top to bottom)
 * @param[in] name  the game's name
 * @param[in] cb  a tap
 * @return the lines under the name (games_ui_refresh() sets them)
 */
static lv_obj_t *card(lv_obj_t *list, int k, const char *name, lv_event_cb_t cb)
{
    lv_obj_t *b = make_btn(list, 12 + (k % 2) * (CARD_W + 12), 80 - LIST_Y + (k / 2) * (CARD_H + 10), CARD_W, CARD_H,
                           NULL, NULL, cb, NULL);
    lv_obj_t *n = make_label(b, &lv_font_montserrat_24, C_TEXT);
    lv_label_set_text(n, name);
    lv_obj_set_width(n, CARD_W - 120);
    lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(n, LV_ALIGN_TOP_LEFT, 112, 22);
    lv_obj_t *sub = make_label(b, &lv_font_montserrat_16, C_MUTED);
    lv_obj_set_width(sub, CARD_W - 28);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(sub, LV_ALIGN_TOP_LEFT, 14, 70);
    return sub;
}

/* (documented in ui_games.h) */
void games_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, const games_ui_cbs_t *cbs)
{
    make_btn(scr, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Back", &lv_font_montserrat_18, back_cb, NULL);
    lv_obj_t *t = make_label(scr, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Games");
    lv_obj_set_pos(t, 150, 20);
    lv_obj_t *list = lv_obj_create(scr);     /* the cards, scrolling under the title */
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, SCR_W, SCR_W - LIST_Y);    /* (the screen is square) */
    lv_obj_set_pos(list, 0, LIST_Y);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);

    s_four_sub = card(list, 0, "Four in a row", cbs->four);       /* a red and a yellow disc */
    lv_obj_t *b = lv_obj_get_parent(s_four_sub);
    card_icon(b, 0, C_RED, true, C_CARD);
    card_icon(b, 1, lv_color_hex(0xF5C518), true, C_CARD);

    s_reversi_sub = card(list, 1, "Reversi", cbs->reversi);       /* a black and a white disc */
    b = lv_obj_get_parent(s_reversi_sub);
    card_icon(b, 0, lv_color_hex(0x202020), true, lv_color_hex(0x2E8B57));
    card_icon(b, 1, lv_color_hex(0xF4F4F4), true, lv_color_hex(0x2E8B57));

    s_mines_sub = card(list, 2, "Mines", cbs->mines);             /* a tile with a flag, a tile with a bomb */
    b = lv_obj_get_parent(s_mines_sub);
    icon_text(card_icon(b, 0, C_ACCENT, false, C_CARD), &font_icons_24, SYMBOL_FLAG, lv_color_white());
    icon_text(card_icon(b, 1, C_ACCENT, false, C_CARD), &font_icons_24, SYMBOL_BOMB, lv_color_white());

    s_pairs_sub = card(list, 3, "Pairs", cbs->pairs);             /* a card face down, one face up */
    b = lv_obj_get_parent(s_pairs_sub);
    icon_text(card_icon(b, 0, C_ACCENT, false, C_CARD), &lv_font_montserrat_24, "?", lv_color_white());
    lv_obj_t *up = card_icon(b, 1, C_CARD2, false, C_CARD);
    if (is_avatars_ready()) {
        lv_obj_t *im = lv_image_create(up);
        lv_image_set_src(im, avatar_image(avatar_group_first(2)));   /* (the animals' first) */
        lv_obj_center(im);
    }

    s_nono_sub = card(list, 4, "Nonogram", cbs->nono);            /* a cell filled, a cell crossed */
    b = lv_obj_get_parent(s_nono_sub);
    card_icon(b, 0, C_ACCENT, false, C_CARD);
    icon_text(card_icon(b, 1, C_CARD2, false, C_CARD), &lv_font_montserrat_24, LV_SYMBOL_CLOSE, C_MUTED);

    s_dots_sub = card(list, 5, "Dots and Boxes", cbs->dots);      /* a box won by each player */
    b = lv_obj_get_parent(s_dots_sub);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *box = card_icon(b, i, lv_color_hex(i ? 0x8E6BD8 : 0xF08C2E), false, C_CARD);
        lv_obj_set_style_bg_opa(box, LV_OPA_50, 0);
        lv_obj_set_style_border_width(box, 4, 0);
        lv_obj_set_style_border_color(box, lv_color_hex(i ? 0x8E6BD8 : 0xF08C2E), 0);
    }

    s_slide_sub = card(list, 6, "Sliding tiles", cbs->slide);     /* tile 1 in place, tile 2 not */
    b = lv_obj_get_parent(s_slide_sub);
    icon_text(card_icon(b, 0, C_ACCENT, false, C_CARD), &lv_font_montserrat_24, "1", lv_color_white());
    icon_text(card_icon(b, 1, C_CARD2, false, C_CARD), &lv_font_montserrat_24, "2", C_TEXT);

    s_lights_sub = card(list, 7, "Lights Out", cbs->lights);     /* a light on, a light off */
    b = lv_obj_get_parent(s_lights_sub);
    card_icon(b, 0, lv_color_hex(0xF5C518), false, C_CARD);
    card_icon(b, 1, C_CARD2, false, C_CARD);

    s_five_sub = card(list, 8, "Five in a row", cbs->five);      /* a black and a white stone */
    b = lv_obj_get_parent(s_five_sub);
    card_icon(b, 0, lv_color_hex(0x1C1C1C), true, lv_color_hex(0xDCB468));
    card_icon(b, 1, lv_color_hex(0xF6F6F2), true, lv_color_hex(0xDCB468));

    s_mancala_sub = card(list, 9, "Mancala", cbs->mancala);     /* two pits with their counts */
    b = lv_obj_get_parent(s_mancala_sub);
    icon_text(card_icon(b, 0, lv_color_hex(0x9A6A30), false, C_CARD), &lv_font_montserrat_24, "4", lv_color_white());
    icon_text(card_icon(b, 1, lv_color_hex(0x9A6A30), false, C_CARD), &lv_font_montserrat_24, "7", lv_color_white());

    s_checkers_sub = card(list, 10, "Checkers", cbs->checkers);  /* a red and a white piece, the white one a king */
    b = lv_obj_get_parent(s_checkers_sub);
    card_icon(b, 0, lv_color_hex(0xC62828), true, lv_color_hex(0x7F1616));
    lv_obj_t *king = card_icon(b, 1, lv_color_hex(0xF4F0E6), true, lv_color_hex(0xA59D8C));
    lv_obj_t *ring = lv_obj_create(king);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 20, 20);
    lv_obj_center(ring);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring, 4, 0);
    lv_obj_set_style_border_color(ring, lv_color_hex(0xE5B53A), 0);

    s_sea_sub = card(list, 11, "Sea battle", cbs->sea);           /* water with a miss, a ship hit */
    b = lv_obj_get_parent(s_sea_sub);
    lv_obj_t *miss = lv_obj_create(card_icon(b, 0, lv_color_hex(0x4A86C0), false, C_CARD));
    lv_obj_remove_style_all(miss);
    lv_obj_set_size(miss, 10, 10);
    lv_obj_center(miss);
    lv_obj_set_style_radius(miss, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(miss, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(miss, lv_color_white(), 0);
    icon_text(card_icon(b, 1, lv_color_hex(0xE0522D), false, C_CARD), &lv_font_montserrat_24, LV_SYMBOL_CLOSE,
              lv_color_white());

    s_morris_sub = card(list, 12, "Morris", cbs->morris);         /* the board's squares, a black piece */
    b = lv_obj_get_parent(s_morris_sub);
    lv_obj_t *wood = card_icon(b, 0, lv_color_hex(0xE9D3A8), false, C_CARD);
    for (int k = 0; k < 2; k++) {
        lv_obj_t *sq = lv_obj_create(wood);
        lv_obj_remove_style_all(sq);
        lv_obj_set_size(sq, k ? 14 : 30, k ? 14 : 30);
        lv_obj_center(sq);
        lv_obj_set_style_border_width(sq, 3, 0);
        lv_obj_set_style_border_color(sq, lv_color_hex(0x5A3A22), 0);
    }
    lv_obj_t *piece = card_icon(b, 1, lv_color_hex(0x2B2B2B), false, C_CARD);   /* (beside the tile, round) */
    lv_obj_set_style_radius(piece, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(piece, 3, 0);
    lv_obj_set_style_border_color(piece, lv_color_hex(0x5C5C5C), 0);

    s_peg_sub = card(list, 13, "Peg solitaire", cbs->peg);       /* a plus of pegs round a hole, and a peg */
    b = lv_obj_get_parent(s_peg_sub);
    lv_obj_t *cross = card_icon(b, 0, lv_color_hex(0xD9B98A), false, C_CARD);
    static const int8_t PX[5] = {0, -1, 1, 0, 0}, PY[5] = {0, 0, 0, -1, 1};
    for (int k = 0; k < 5; k++) {
        lv_obj_t *p = lv_obj_create(cross);
        lv_obj_remove_style_all(p);
        lv_obj_set_size(p, 10, 10);
        lv_obj_align(p, LV_ALIGN_CENTER, PX[k] * 12, PY[k] * 12);
        lv_obj_set_style_radius(p, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(p, lv_color_hex(k ? 0xE0A030 : 0x6B4A2B), 0);
    }
    lv_obj_t *peg = card_icon(b, 1, lv_color_hex(0xE0A030), false, C_CARD);
    lv_obj_set_style_radius(peg, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(peg, 3, 0);
    lv_obj_set_style_border_color(peg, lv_color_hex(0x9A6A1C), 0);

    lv_obj_t *foot = make_wrap_text(list, &lv_font_montserrat_16, C_MUTED,
                                    "Just for fun: nothing is kept, no statistics or trophies. A game left half-played "
                                    "waits until the board is switched off.");
    lv_obj_set_width(foot, SCR_W - 48);
    lv_obj_set_style_text_align(foot, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(foot, 24, 80 - LIST_Y + (GAMES + 1) / 2 * (CARD_H + 10) + 14);   /* (under the last row) */
    lv_obj_set_style_margin_bottom(foot, 24, 0);
    games_ui_refresh();
}

/**
 * @brief A card's lines: what it is, or that a game waits.
 * @param[in] sub  the card's lines (NULL: not built yet)
 * @param[in] is_going  a game is in progress
 * @param[in] what  what the game is
 */
static void card_text(lv_obj_t *sub, bool is_going, const char *what)
{
    if (sub) {
        lv_label_set_text(sub, is_going ? "A game in progress: tap to carry on" : what);
    }
}

/* (documented in ui_games.h) */
void games_ui_refresh(void)
{
    card_text(s_four_sub, is_four_in_progress(), "Four in a line wins: two players, or against the board");
    card_text(s_reversi_sub, is_reversi_in_progress(), "Trap discs to flip them: two players, or against the board");
    card_text(s_mines_sub, is_mines_in_progress(), "Clear the grid without a guess: Easy, Medium, Hard");
    card_text(s_pairs_sub, is_pairs_in_progress(), "Find the matching emoji: alone, or two taking turns");
    card_text(s_nono_sub, is_nono_in_progress(), "Fill the cells the numbers ask for, and a picture appears");
    card_text(s_dots_sub, is_dots_in_progress(), "Close boxes to win them: two players, or against the board");
    card_text(s_slide_sub, is_slide_in_progress(), "Slide the numbered tiles back in order: 3 x 3 to 5 x 5");
    card_text(s_lights_sub, is_lights_in_progress(), "A tap switches a light and its neighbours: turn them all off");
    card_text(s_five_sub, is_five_in_progress(), "Five stones in a line wins: two players, or against the board");
    card_text(s_mancala_sub, is_mancala_in_progress(), "Sow seeds round the board, capture, fill your store");
    card_text(s_checkers_sub, is_checkers_in_progress(), "Jump the other pieces: two players, or against the board");
    card_text(s_sea_sub, is_sea_in_progress(), "Find and sink the board's hidden fleet before it sinks yours");
    card_text(s_morris_sub, is_morris_in_progress(), "Make mills to take pieces: two players, or against the board");
    card_text(s_peg_sub, is_peg_in_progress(), "Jump pegs until one is left, in the centre: six patterns");
}

/**
 * @brief An object's centre on the screen.
 * @param[in] o  the object
 * @param[out] x  gets it
 * @param[out] y  ...
 */
static void obj_centre(lv_obj_t *o, int *x, int *y)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    *x = (a.x1 + a.x2) / 2;
    *y = (a.y1 + a.y2) / 2;
}

/* (documented in ui_games.h) */
void games_dump_tap(games_dump_fn out, lv_obj_t *cell, lv_obj_t *right, lv_obj_t *down)
{
    int x, y, xr = 0, yr = 0, xd = 0, yd = 0;
    obj_centre(cell, &x, &y);
    if (right) {
        obj_centre(right, &xr, &yr);
    }
    if (down) {
        obj_centre(down, &xd, &yd);
    }
    out("TAP %d %d %d %d\n", x, y, right ? xr - x : 0, down ? yd - y : 0);
}

/* (documented in ui_games.h) */
const char *games_mode_name(int mode)
{
    static const char *const NAME[] = {"2p", "easy", "medium", "hard"};
    return mode >= 0 && mode <= 3 ? NAME[mode] : "?";
}
