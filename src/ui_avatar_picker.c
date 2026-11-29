/**
 * @file ui_avatar_picker.c
 * @ingroup ui_players
 * @brief The avatar picker (Players > ⋮ > Avatar): every emoji in a scrolling grid, a row of group buttons, None,
 *        a search by name or keyword ("robot", "happy", "flag japan": avatar_search_core.h), and a row of skin tones
 *        the people and hands are shown in (avatar_tones.h).
 */
#include "ui_internal.h"
#include "avatar_search_core.h"
#include "avatar_store.h"
#include "esp_heap_caps.h"

_Static_assert(AVATAR_WORD_COUNT == AVATAR_COUNT, "avatar_words.c is for another avatar set: tools/gen_avatar_words.py");

/* this file's own functions, in any order */
static void player_avatar_set(int k);
static void av_none_cb(lv_event_t *e);
static void av_grid_click_cb(lv_event_t *e);
static void av_grid_draw_cb(lv_event_t *e);
static void av_scroll_cb(lv_event_t *e);
static void av_group_cb(lv_event_t *e);
static void av_search_cb(lv_event_t *e);
static void av_search_done(const char *text);
static void av_search_show(void);
static void av_tone_cb(lv_event_t *e);
static void av_tone_marks(void);
static int av_shown(int k);
static int av_rows(void);
static int av_at(int row, int col);

static lv_obj_t *av_scroll;               /**< the picker's emoji, scrolling */
static lv_obj_t *av_grid;                 /**< ... drawn on this */
static lv_obj_t *av_group_btn[AVATAR_GROUPS];   /**< the groups' buttons (each one's first emoji) */
static int av_cur;                        /**< the player's avatar, 0 = none (1..AVATAR_ALL: toned ones too) */
static int av_tone;                       /**< the skin tone the grid shows, 0 as they come, 1 light .. 5 dark */
static lv_obj_t *av_tone_btn[AVATAR_TONES + 1];   /**< the tones' swatches (as they come, then light .. dark) */
static lv_obj_t *av_search_btn;           /**< the magnifier: search (lit while a search's emoji show) */
static lv_obj_t *av_found_lbl;            /**< instead of the group buttons while searching: how many were found */
static uint16_t *av_found;                /**< the emoji a search found, in the set's order (PSRAM) */
static int av_nfound = -1;                /**< how many (-1: no search, every emoji by group) */
static char av_query[33];                 /**< the search */

/**
 * @brief The grid's rows: every emoji by group, or a search's.
 * @return how many
 */
static int av_rows(void)
{
    return av_nfound < 0 ? players_av_rows() : (av_nfound + AV_COLS - 1) / AV_COLS;
}

/**
 * @brief The image an emoji of the grid shows: in the tone picked, if it comes in that tone (and the toned ones are
 *        in: else as it is).
 * @param[in] k  the emoji, 0..AVATAR_COUNT-1
 * @return its image (avatar_image()), 0..AVATAR_ALL-1
 */
static int av_shown(int k)
{
    return av_tone && is_avatar_tones_ready() ? avatar_in_tone(k, av_tone) : k;
}

/**
 * @brief The emoji at a place in the grid: by group, or the search's in order.
 * @param[in] row  the row
 * @param[in] col  the column
 * @return the avatar (0..AVATAR_COUNT-1), -1: none there
 */
static int av_at(int row, int col)
{
    if (av_nfound < 0) {
        return players_av_at(row, col);
    }
    const int i = row * AV_COLS + col;
    return col < AV_COLS && i < av_nfound && i < AVATAR_COUNT ? av_found[i] : -1;
}

/**
 * @brief The picker's choice: who plays now gets it, the picker closes.
 * @param[in] k  1..AVATAR_COUNT, 0 = none
 */
static void player_avatar_set(int k)
{
    ctx_menu_close();
    av_scroll = av_grid = NULL;
    if (players_set_avatar(k)) {
        render_players();
    }
}

/**
 * @brief The picker's None.
 * @param[in] e  the event
 */
static void av_none_cb(lv_event_t *e)
{
    player_avatar_set(0);
}

/**
 * @brief A tap on the picker's emoji: that one.
 * @param[in] e  the event
 */
static void av_grid_click_cb(lv_event_t *e)
{
    lv_point_t p;
    lv_area_t a;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_obj_get_coords(av_grid, &a);
    int k = av_at((p.y - a.y1) / AV_CELL, (p.x - a.x1) / AV_CELL);
    if (k >= 0) {
        player_avatar_set(av_shown(k) + 1);   /* (in the tone picked; not the empty end of a group's last row) */
    }
}

/**
 * @brief Draws the picker's emoji (just the rows in view), the player's own outlined.
 * @param[in] e  the draw event
 */
static void av_grid_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(av_grid, &a);
    int top = lv_obj_get_scroll_y(av_scroll), h = lv_obj_get_height(av_scroll);
    int r0 = top / AV_CELL - 1, r1 = (top + h) / AV_CELL + 1;   /* just the rows in view */
    if (r0 < 0) {
        r0 = 0;
    }
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    for (int r = r0; r <= r1 && r < av_rows(); r++) {
        for (int c = 0; c < AV_COLS; c++) {
            int k = av_at(r, c);
            if (k < 0) {
                break;
            }
            lv_area_t cell = {a.x1 + c * AV_CELL, a.y1 + r * AV_CELL, a.x1 + (c + 1) * AV_CELL - 1,
                              a.y1 + (r + 1) * AV_CELL - 1
                             };
            const int shown = av_shown(k);
            if (shown + 1 == av_cur) {               /* the one they have */
                lv_draw_rect_dsc_t rd;
                lv_draw_rect_dsc_init(&rd);
                rd.bg_opa = LV_OPA_TRANSP;
                rd.border_color = C_ACCENT;
                rd.border_width = 3;
                rd.radius = 12;
                lv_draw_rect(layer, &rd, &cell);
            }
            int o = (AV_CELL - AVATAR_SIZE) / 2;
            lv_area_t im = {cell.x1 + o, cell.y1 + o, cell.x1 + o + AVATAR_SIZE - 1, cell.y1 + o + AVATAR_SIZE - 1};
            d.src = avatar_image(shown);
            lv_draw_image(layer, &d, &im);
        }
    }
}

/**
 * @brief The group at the top of the view, checked in the row of groups.
 * @param[in] e  the event (may be NULL)
 */
static void av_scroll_cb(lv_event_t *e)
{
    if (av_nfound >= 0) {
        return;                                     /* (a search's emoji: no groups) */
    }
    int g = players_av_row_group((lv_obj_get_scroll_y(av_scroll) + AV_CELL / 2) / AV_CELL);
    for (int i = 0; i < AVATAR_GROUPS; i++) {
        lv_obj_set_state(av_group_btn[i], LV_STATE_CHECKED, i == g);
    }
}

/**
 * @brief A group's button: scrolls to it.
 * @param[in] e  the event (user data: the group)
 */
static void av_group_cb(lv_event_t *e)
{
    int g = (int)(intptr_t)lv_event_get_user_data(e);
    lv_obj_scroll_to_y(av_scroll, players_av_row_first(g) * AV_CELL, LV_ANIM_ON);
}

/**
 * @brief Shows a search's emoji (or, none: every emoji by group again): the grid's size, the group buttons or how
 *        many were found, the magnifier lit, back to the top.
 */
static void av_search_show(void)
{
    const bool on = av_nfound >= 0;
    for (int g = 0; g < AVATAR_GROUPS; g++) {
        lv_obj_set_hidden(av_group_btn[g], on);
    }
    lv_obj_set_hidden(av_found_lbl, !on);
    if (on && av_nfound) {
        lv_label_set_text_fmt(av_found_lbl, "%d found: %s", av_nfound, av_query);
    } else if (on) {
        lv_label_set_text_fmt(av_found_lbl, "Nothing found: %s. Try another word (cat, heart, flag).", av_query);
    }
    lv_obj_set_state(av_search_btn, LV_STATE_CHECKED, on);
    lv_obj_set_style_text_color(lv_obj_get_child(av_search_btn, 0), on ? lv_color_white() : C_TEXT, 0);
    lv_obj_set_height(av_grid, (av_rows() ? av_rows() : 1) * AV_CELL);
    lv_obj_scroll_to_y(av_scroll, 0, LV_ANIM_OFF);
    lv_obj_invalidate(av_grid);
    av_scroll_cb(NULL);
}

/**
 * @brief The search box's Search: the emoji whose name or keywords start with every word typed (nothing typed:
 *        every emoji again).
 * @param[in] text  what was typed
 */
static void av_search_done(const char *text)
{
    while (*text == ' ') {
        text++;
    }
    snprintf(av_query, sizeof(av_query), "%s", text);
    for (size_t n = strlen(av_query); n && av_query[n - 1] == ' '; n--) {
        av_query[n - 1] = 0;
    }
    if (!av_found) {
        av_found = heap_caps_malloc(sizeof(*av_found) * AVATAR_COUNT, MALLOC_CAP_SPIRAM);
    }
    av_nfound = av_query[0] && av_found ? avatar_search(av_query, av_found, AVATAR_COUNT) : -1;
    if (av_grid) {
        av_search_show();
    }
}

/**
 * @brief The picker's magnifier: a box to type a name or keyword in, holding the search on now.
 * @param[in] e  the event
 */
static void av_search_cb(lv_event_t *e)
{
    (void)e;
    nd_open_ex("Search emoji", av_query, "robot, cat, happy, flag japan", (int)sizeof(av_query) - 1, "Search",
               av_search_done);
}

/** @brief The tone swatches: the one picked outlined. */
static void av_tone_marks(void)
{
    for (int t = 0; t <= AVATAR_TONES; t++) {
        lv_obj_set_style_border_width(av_tone_btn[t], t == av_tone ? 3 : 0, 0);
    }
}

/**
 * @brief A tone's swatch: the people and hands in that tone (the first swatch: as they come).
 * @param[in] e  the event (user data: the tone, 0..AVATAR_TONES)
 */
static void av_tone_cb(lv_event_t *e)
{
    av_tone = (int)(intptr_t)lv_event_get_user_data(e);
    av_tone_marks();
    lv_obj_invalidate(av_grid);
}

/* (documented in ui_internal.h) */
void player_avatar_cb(lv_event_t *e)
{
    const stats_player_t *pl = players_current();
    if (!pl) {
        return;
    }
    av_cur = pl->avatar <= AVATAR_ALL ? pl->avatar : 0;
    int cur_tone = 0;
    const int cur_base = av_cur ? avatar_untoned(av_cur - 1, &cur_tone) : -1;   /* (theirs: its tone picked) */
    av_tone = cur_tone;
    av_nfound = -1;                                 /* (a new picker: every emoji, no search) */
    av_query[0] = 0;
    players_av_layout(AV_COLS);
    const int inner = AV_COLS * AV_CELL, card_h = SCR_W - 68 - 16;
    lv_obj_t *card = ctx_card_open(players_menu_btn(), inner + 2 * 6 + 2);
    lv_obj_set_height(card, card_h);

    /* the title and None */
    lv_obj_t *top = lv_obj_create(card);
    lv_obj_remove_style_all(top);
    lv_obj_set_size(top, inner, 44);
    lv_obj_t *t = make_label(top, &lv_font_montserrat_18, C_TEXT);
    lv_label_set_text_fmt(t, "Avatar for %s", pl->name);
    lv_obj_set_width(t, inner - 120 - 56);
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 6, 0);
    lv_obj_t *none = make_btn(top, 0, 0, 104, 40, LV_SYMBOL_CLOSE "  None", &lv_font_montserrat_16, av_none_cb, NULL);
    lv_obj_set_style_bg_color(none, C_CARD2, 0);
    if (!av_cur) {
        lv_obj_set_style_border_color(none, C_ACCENT, 0);
        lv_obj_set_style_border_width(none, 2, 0);
    }
    lv_obj_align(none, LV_ALIGN_RIGHT_MID, 0, 0);
    /* the search, left of None: a name or a keyword ("robot", "happy", "flag japan") */
    av_search_btn = make_btn(top, 0, 0, 48, 40, SYMBOL_SEARCH, &font_icons_24, av_search_cb, NULL);
    lv_obj_set_style_bg_color(av_search_btn, C_CARD2, 0);
    lv_obj_set_style_bg_color(av_search_btn, C_ACCENT, LV_STATE_CHECKED);
    lv_obj_align(av_search_btn, LV_ALIGN_RIGHT_MID, -112, 0);

    /* the groups: each one's first emoji */
    lv_obj_t *gr = lv_obj_create(card);
    lv_obj_remove_style_all(gr);
    lv_obj_set_size(gr, inner, 48);
    lv_obj_set_flex_flow(gr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(gr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    for (int g = 0; g < AVATAR_GROUPS; g++) {
        lv_obj_t *b = make_btn(gr, 0, 0, 46, 46, NULL, NULL, av_group_cb, (void *)(intptr_t)g);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(b, C_CARD2, LV_STATE_CHECKED);   /* (not the accent: the emoji's colours) */
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(b, C_CARD2, LV_STATE_PRESSED);
        lv_obj_t *im = lv_image_create(b);
        lv_image_set_src(im, avatar_image(avatar_group_first(g)));
        lv_obj_center(im);
        av_group_btn[g] = b;
    }
    av_found_lbl = make_label(gr, &lv_font_montserrat_16, C_MUTED);   /* (instead of the groups while searching) */
    lv_obj_set_width(av_found_lbl, inner - 12);
    lv_label_set_long_mode(av_found_lbl, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_hidden(av_found_lbl, true);
    /* the skin tones: the people and hands in the one picked (the first: as they come, yellow) */
    static const uint32_t TONE_RGB[AVATAR_TONES + 1] = {0xFFC83D, 0xF7DECE, 0xF3D2A2, 0xD5AB88, 0xAF7E57, 0x7C533E};
    lv_obj_t *tr = lv_obj_create(card);
    lv_obj_remove_style_all(tr);
    lv_obj_set_size(tr, inner, 40);
    lv_obj_set_flex_flow(tr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(tr, 12, 0);
    lv_obj_set_style_pad_left(tr, 6, 0);
    lv_obj_t *tl = make_label(tr, &lv_font_montserrat_16, C_MUTED);
    lv_label_set_text(tl, "Skin tone");
    for (int t = 0; t <= AVATAR_TONES; t++) {
        lv_obj_t *b = lv_button_create(tr);
        lv_obj_set_size(b, 32, 32);
        lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(TONE_RGB[t]), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(TONE_RGB[t]), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(b, C_ACCENT, 0);
        lv_obj_add_event_cb(b, av_tone_cb, LV_EVENT_CLICKED, (void *)(intptr_t)t);
        av_tone_btn[t] = b;
    }
    av_tone_marks();

    lv_obj_t *line = lv_obj_create(card);
    lv_obj_remove_style_all(line);
    lv_obj_set_size(line, inner, 1);
    lv_obj_set_style_bg_color(line, C_CARD2, 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);

    /* the emoji */
    av_scroll = lv_obj_create(card);
    lv_obj_remove_style_all(av_scroll);
    lv_obj_set_width(av_scroll, inner);
    lv_obj_set_flex_grow(av_scroll, 1);
    lv_obj_set_scroll_dir(av_scroll, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(av_scroll, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_add_event_cb(av_scroll, av_scroll_cb, LV_EVENT_SCROLL, NULL);
    av_grid = lv_obj_create(av_scroll);
    lv_obj_remove_style_all(av_grid);
    lv_obj_set_size(av_grid, inner, av_rows() * AV_CELL);
    lv_obj_set_scrollable(av_grid, false);
    lv_obj_set_clickable(av_grid, true);
    lv_obj_add_event_cb(av_grid, av_grid_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(av_grid, av_grid_click_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_update_layout(card);
    if (av_cur) {                                    /* to theirs (a toned one: where its emoji is) */
        lv_obj_scroll_to_y(av_scroll, players_av_row_of(cur_base) * AV_CELL, LV_ANIM_OFF);
    }
    av_scroll_cb(NULL);
}
