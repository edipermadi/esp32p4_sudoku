/**
 * @file ui_gameplays.c
 * @ingroup ui_replay
 * @brief Gameplays (Home): every solve with a move log, newest first, a page of STATS_MAX_DAY_ROWS at
 *        a time from sudoku.db. Tap one to replay it (the Replay screen; Back returns here), or
 *        MP4 to save it as a video. The magnifier searches them (who played, the puzzle, its variant and level,
 *        the day: plays_search_core.h). The pages: gameplays_list.h.
 */
#include "build_options.h"
#include "ui_internal.h"
#include "gameplays_core.h"

static void plays_hint(const char *text);
static void plays_row_cb(lv_event_t *e);
#if SUDOKU_VIDEO_EXPORT
static void plays_export_cb(lv_event_t *e);
#endif
static void plays_pager_update(void);
static void render_plays(const stats_plays_t *p);
static void plays_page_cb(lv_event_t *e);
static void plays_end_cb(lv_event_t *e);
static void plays_search_cb(lv_event_t *e);
static void plays_search_done(const char *text);
static void plays_search_lit(void);

static lv_obj_t *scr_plays;               /**< the screen */
static lv_obj_t *pl_list;                 /**< the rows */
static lv_obj_t *pl_count;                /**< "1-40 of 120" */
static lv_obj_t *pl_first;                /**< ⏮: the first page (the newest) */
static lv_obj_t *pl_newer;                /**< ‹: Newer (the page before) */
static lv_obj_t *pl_older;                /**< ›: Older (the page after) */
static lv_obj_t *pl_last;                 /**< ⏭: the last page (the oldest) */
static lv_obj_t *pl_search;               /**< the magnifier: search (lit while a search's results show) */
static lv_obj_t *pl_hint;                 /**< a line of text instead of the rows (loading, nothing yet, why not) */

/** @brief A row's card, made once and filled in for each page (rebuilding 40 cards each page made Older feel slow). */
typedef struct {
    lv_obj_t *card;                       /**< the card (hidden when the page has fewer rows) */
    lv_obj_t *badge;                      /**< its player's avatar or dot (remade only when the player's look changes) */
    lv_obj_t *who;                        /**< "player   -   puzzle" */
    lv_obj_t *what;                       /**< when, the time, mistakes, hints, no notes */
    char player[STORE_NAME_LEN];          /**< whose badge it shows */
    int avatar;                           /**< ... with this avatar (0: a dot) */
    int color;                            /**< ... and colour */
} plays_card_t;
static plays_card_t pl_cards[STATS_MAX_DAY_ROWS];   /**< the cards (card NULL: not made yet) */

static plays_card_t *plays_card(int i);
static void plays_card_fill(plays_card_t *c, const stats_day_row_t *r);

/**
 * @brief Replaces the list with a line of text (loading, nothing yet, why not).
 * @param[in] text  the text
 */
static void plays_hint(const char *text)
{
    for (int i = 0; i < STATS_MAX_DAY_ROWS && pl_cards[i].card; i++) {
        lv_obj_set_hidden(pl_cards[i].card, true);
    }
    lv_label_set_text(pl_hint, text);
    lv_obj_set_hidden(pl_hint, false);
}

/**
 * @brief A row's card, made the first time it's needed: the badge's place, who and what, the play mark and MP4
 *        (their taps carry the row).
 * @param[in] i  the row, 0..STATS_MAX_DAY_ROWS-1
 * @return it
 */
static plays_card_t *plays_card(int i)
{
    plays_card_t *c = &pl_cards[i];
    if (c->card) {
        return c;
    }
    lv_obj_t *card = c->card = lv_obj_create(pl_list);
    lv_obj_set_size(card, LV_PCT(100), 76);
    lv_obj_set_style_bg_color(card, C_CARD, 0);
    lv_obj_set_style_bg_color(card, C_CARD2, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_radius(card, 10, 0);
    lv_obj_set_style_pad_hor(card, 16, 0);
    lv_obj_set_scrollable(card, false);
    lv_obj_add_event_cb(card, plays_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    c->who = make_label(card, &lv_font_montserrat_18, C_TEXT);
    lv_obj_align(c->who, LV_ALIGN_LEFT_MID, 44, -13);
    c->what = make_label(card, &lv_font_montserrat_14, C_MUTED);
    lv_obj_align(c->what, LV_ALIGN_LEFT_MID, 44, 14);
    lv_obj_t *play = make_label(card, &lv_font_montserrat_24, C_ACCENT);
    lv_label_set_text(play, LV_SYMBOL_PLAY);
    lv_obj_align(play, LV_ALIGN_RIGHT_MID, 0, 0);
#if SUDOKU_VIDEO_EXPORT                         /* (build_options.h: left out, no MP4 button) */
    lv_obj_t *mp4 = make_btn(card, 0, 0, 96, 52, LV_SYMBOL_DOWNLOAD "  MP4", &lv_font_montserrat_16,
                             plays_export_cb, (void *)(intptr_t)i);   /* save as a video */
    lv_obj_set_style_bg_color(mp4, C_CARD2, 0);
    lv_obj_align(mp4, LV_ALIGN_RIGHT_MID, -44, 0);
#endif
    c->player[0] = 0;
    c->avatar = c->color = -1;                      /* (no badge yet: plays_card_fill() makes it) */
    return c;
}

/**
 * @brief Fills a card in with a solve: who (its badge, remade only when the player's look changed), the puzzle,
 *        when, the time, mistakes, hints, no notes.
 * @param[in,out] c  the card
 * @param[in] r      the solve
 */
static void plays_card_fill(plays_card_t *c, const stats_day_row_t *r)
{
    const stats_player_t *pl = player_find(0, r->player);
    const int avatar = pl ? pl->avatar : 0, color = pl ? pl->color : 0;
    if (!c->badge || strcmp(c->player, r->player) || avatar != c->avatar || color != c->color) {
        if (c->badge) {
            lv_obj_delete(c->badge);
        }
        c->badge = player_badge(c->card, pl, -1, AVATAR_SIZE, 12);
        lv_obj_align(c->badge, LV_ALIGN_LEFT_MID, -4, 0);
        snprintf(c->player, sizeof(c->player), "%s", r->player);
        c->avatar = avatar;
        c->color = color;
    }
    char name[40], took[16], when[40], line[128];
    puzzle_name(r->puzzle, name, sizeof(name));
    fmt_time(took, sizeof(took), r->seconds);
    if (r->finished_at) {
        time_t tt = (time_t)r->finished_at;
        struct tm tm;
        localtime_r(&tt, &tm);
        strftime(when, sizeof(when), "%a %d %b %Y, %H:%M", &tm);
    } else {
        snprintf(when, sizeof(when), "Date unknown");
    }
    lv_label_set_text_fmt(c->who, "%s   -   %s", r->player, name);
    snprintf(line, sizeof(line), "%s   -   %s   -   %u mistake%s", when, took,
             (unsigned)r->mistakes, r->mistakes == 1 ? "" : "s");
    if (r->hints) {
        size_t len = strlen(line);
        snprintf(line + len, sizeof(line) - len, "   -   %u hint%s", (unsigned)r->hints, r->hints == 1 ? "" : "s");
    }
    if (r->flags & GAME_FLAG_NO_NOTES) {
        size_t len = strlen(line);
        snprintf(line + len, sizeof(line) - len, "   -   no notes");
    }
    lv_label_set_text(c->what, line);
    lv_obj_set_hidden(c->card, false);
}

/**
 * @brief A row: its replay.
 * @param[in] e  the event (user data: the row)
 */
static void plays_row_cb(lv_event_t *e)
{
    gameplays_open((int)(intptr_t)lv_event_get_user_data(e), false);
}

#if SUDOKU_VIDEO_EXPORT
/**
 * @brief A row's MP4: the solve exported as a video.
 * @param[in] e  the event (user data: the row)
 */
static void plays_export_cb(lv_event_t *e)
{
    gameplays_open((int)(intptr_t)lv_event_get_user_data(e), true);
}
#endif

/** @brief ⏮ ‹ › ⏭: shown when there's more than a page, greyed out at either end. */
static void plays_pager_update(void)
{
    bool newer = is_gameplays_newer(), older = is_gameplays_older();
    lv_obj_t *const btn[] = {pl_first, pl_newer, pl_older, pl_last};
    for (int i = 0; i < 4; i++) {
        lv_obj_set_state(btn[i], LV_STATE_DISABLED, i < 2 ? !newer : !older);
        lv_obj_set_hidden(btn[i], !newer && !older);
    }
}

/**
 * @brief Shows a page: the count, a card per solve (who, the puzzle, when, the time, mistakes,
 *        hints, no notes) with its replay and MP4 buttons.
 * @param[in] p  the page
 */
static void render_plays(const stats_plays_t *p)
{
    if (p->total == 0 && p->searched) {
        lv_label_set_text(pl_count, "0 found");
        plays_hint("Nothing matches. Try a player's name, a puzzle (Gnome 2, #14), a variant (Killer), a level "
                   "(Hard), a day (Nov, 2026, Sat) or \"no notes\", or several words together. Search with "
                   "nothing typed to see every game again.");
    } else if (p->total == 0) {
        lv_label_set_text(pl_count, "");
        plays_hint("No recorded games yet. Solve a puzzle and it shows up here, ready to replay.");
    } else {
        lv_label_set_text_fmt(pl_count, "%d-%d of %d%s", p->offset + 1, p->offset + p->n, p->total,
                              p->searched ? " found" : "");
        lv_obj_set_hidden(pl_hint, true);
        /* (the cards are kept and filled in again: making 40 new ones each page kept the UI busy) */
        for (int i = 0; i < STATS_MAX_DAY_ROWS; i++) {
            if (i < p->n) {
                plays_card_fill(plays_card(i), &p->rows[i]);
            } else if (pl_cards[i].card) {
                lv_obj_set_hidden(pl_cards[i].card, true);
            }
        }
    }
    lv_obj_scroll_to_y(pl_list, 0, LV_ANIM_OFF);
    plays_pager_update();
}

/**
 * @brief Asks for a page (without sudoku.db: why not).
 * @param[in] offset  its first row
 */
void plays_ask(int offset)
{
    if (!gameplays_ask(offset)) {
        lv_label_set_text(pl_count, "");
        plays_hint("No sudoku.db: insert a FAT32 microSD card before switching on to keep recorded games.");
        plays_pager_update();
    }
}

/**
 * @brief Newer / Older: the page before or after.
 * @param[in] e  the event (user data: -1 newer, +1 older)
 */
static void plays_page_cb(lv_event_t *e)
{
    gameplays_page((int)(intptr_t)lv_event_get_user_data(e));   /* -1 newer, +1 older */
}

/**
 * @brief ⏮ / ⏭: the first page or the last.
 * @param[in] e  the event (user data: 0 first, 1 last)
 */
static void plays_end_cb(lv_event_t *e)
{
    gameplays_end(lv_event_get_user_data(e) != NULL);
}

/** @brief The magnifier: lit (accent, white icon) while a search is on. */
static void plays_search_lit(void)
{
    const bool on = is_gameplays_search();
    lv_obj_set_state(pl_search, LV_STATE_CHECKED, on);
    lv_obj_set_style_text_color(lv_obj_get_child(pl_search, 0), on ? lv_color_white() : C_TEXT, 0);
}

/**
 * @brief The search box's Search: the first page of what matches (nothing typed: every solve again).
 * @param[in] text  what was typed
 */
static void plays_search_done(const char *text)
{
    gameplays_set_query(text);
    plays_search_lit();
    plays_hint(is_gameplays_search() ? "Searching..." : "Loading...");
    plays_ask(0);
}

/**
 * @brief The magnifier: a box to type the search in, holding the one on now.
 * @param[in] e  the event
 */
static void plays_search_cb(lv_event_t *e)
{
    (void)e;
    nd_open_ex("Search gameplays", gameplays_query(), "Player, puzzle, variant, level, day", GAMEPLAYS_QUERY_LEN,
               "Search", plays_search_done);
}

/* (documented in ui_internal.h) */
void plays_search_clear(void)
{
    gameplays_set_query(NULL);
    if (pl_search) {
        plays_search_lit();
    }
}

/** @brief sudoku.db's answer, a page, shown (from the UI's poll). */
void plays_poll(void)
{
    const stats_plays_t *p = gameplays_take();
    if (p) {
        render_plays(p);
    }
}

/** @brief Builds the screen: Home, the title, the count, the search, the list, and the pager (⏮ ‹ › ⏭). */
void build_plays(void)
{
    scr_plays = make_screen();
    make_btn(scr_plays, 12, 10, 120, 52, LV_SYMBOL_LEFT "  Home", &lv_font_montserrat_18, home_cb, NULL);
    lv_obj_t *t = make_label(scr_plays, &lv_font_montserrat_28, C_TEXT);
    lv_label_set_text(t, "Gameplays");
    lv_obj_set_pos(t, 150, 20);
    /* the search, top right: who played, the puzzle, its variant and level, the day */
    pl_search = make_btn(scr_plays, SCR_W - 12 - 52, 10, 52, 52, SYMBOL_SEARCH, &font_icons_24, plays_search_cb, NULL);
    lv_obj_set_style_bg_color(pl_search, C_CARD, 0);
    lv_obj_set_style_bg_color(pl_search, C_ACCENT, LV_STATE_CHECKED);
    lv_obj_set_style_radius(pl_search, 10, 0);
    plays_search_lit();                             /* (a rebuild, the theme changed: as it was) */
    pl_count = make_label(scr_plays, &lv_font_montserrat_16, C_MUTED);
    lv_obj_align(pl_count, LV_ALIGN_TOP_RIGHT, -(12 + 52 + 14), 28);
    lv_label_set_text(pl_count, "");

    pl_list = lv_obj_create(scr_plays);
    lv_obj_remove_style_all(pl_list);
    lv_obj_set_pos(pl_list, 12, 74);
    lv_obj_set_size(pl_list, SCR_W - 24, SCR_W - 74 - 72);
    lv_obj_set_flex_flow(pl_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(pl_list, 8, 0);
    lv_obj_set_scroll_dir(pl_list, LV_DIR_VER);
    memset(pl_cards, 0, sizeof(pl_cards));          /* (a rebuild, the theme changed: new cards when needed) */
    pl_hint = make_label(pl_list, &lv_font_montserrat_16, C_MUTED);
    lv_obj_set_width(pl_hint, LV_PCT(100));
    lv_label_set_long_mode(pl_hint, LV_LABEL_LONG_MODE_WRAP);

    /* the pager, icons only: the first page and the newer one at the left, the older one and the last at the right */
    const int pw = 72, py = SCR_W - 62;
    pl_first = make_btn(scr_plays, 12, py, pw, 52, LV_SYMBOL_PREV, &lv_font_montserrat_24, plays_end_cb, NULL);
    pl_newer = make_btn(scr_plays, 12 + pw + 12, py, pw, 52, LV_SYMBOL_LEFT, &lv_font_montserrat_24, plays_page_cb,
                        (void *)(intptr_t)-1);
    pl_older = make_btn(scr_plays, SCR_W - 12 - 2 * pw - 12, py, pw, 52, LV_SYMBOL_RIGHT, &lv_font_montserrat_24,
                        plays_page_cb, (void *)(intptr_t)1);
    pl_last = make_btn(scr_plays, SCR_W - 12 - pw, py, pw, 52, LV_SYMBOL_NEXT, &lv_font_montserrat_24, plays_end_cb,
                       (void *)(intptr_t)1);
    lv_obj_t *const pager[] = {pl_first, pl_newer, pl_older, pl_last};
    for (int i = 0; i < 4; i++) {
        lv_obj_set_style_text_opa(lv_obj_get_child(pager[i], 0), LV_OPA_40, LV_STATE_DISABLED);
        lv_obj_set_hidden(pager[i], true);
    }
    plays_hint("Loading...");
}

/* ---- accessors: the other UI files reach this file's state through these */
/** @brief The Gameplays screen. @return it (NULL before build_plays()) */
lv_obj_t *screen_plays(void) { return scr_plays; }
