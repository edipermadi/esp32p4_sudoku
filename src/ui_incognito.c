/**
 * @file ui_incognito.c
 * @ingroup ui_home
 * @brief Incognito (Home's second page, and its eye in Home's status icons): playing on a fresh database in PSRAM
 *        (stats_db_set_incognito()): no progress to start with, and nothing played is kept; settings and players are;
 *        nothing is written to the card (incognito_blocks_files()). Asked first both ways.
 */
#include "ui_internal.h"
#include "store.h"
#include "ui_settings.h"

/* this file's own functions, in any order */
static void incognito_start_cb(lv_event_t *e);
static void incognito_leave_cb(lv_event_t *e);

/**
 * @brief The start dialog's Start: the fresh database made, incognito on (or why not); every screen from it, Home.
 * @param[in] e  the event (user data: the dialog)
 */
static void incognito_start_cb(lv_event_t *e)
{
    lv_msgbox_close_async((lv_obj_t *)lv_event_get_user_data(e));
    static saved_game_t g;
    if (!stats_db_set_incognito(true, &g)) {
        sudoku_ui_notice("Couldn't start incognito: no room for its database.", 4000);
        return;
    }
    store_set_game(&g);                             /* (none: a fresh start) */
    store_load_game_moves();
    settings_reload(false, true);                   /* (every screen from the fresh database, then Home) */
    sudoku_ui_notice("Incognito: a fresh start, and what you play now isn't kept.", 3000);
}

/**
 * @brief The leave dialog's Leave: the fresh database dropped, sudoku.db's progress back (its game in progress too), every
 *        screen redrawn from it, Home.
 * @param[in] e  the event (user data: the dialog)
 */
static void incognito_leave_cb(lv_event_t *e)
{
    lv_msgbox_close_async((lv_obj_t *)lv_event_get_user_data(e));
    static saved_game_t g;
    if (!stats_db_set_incognito(false, &g)) {
        sudoku_ui_notice("Couldn't leave incognito: the database didn't answer. Try again.", 4000);
        return;
    }
    store_set_game(&g);                             /* (the game before incognito, as sudoku.db has it) */
    store_load_game_moves();
    settings_reload(false, true);                   /* (every screen from sudoku.db again, then Home) */
    sudoku_ui_notice("Incognito ended: back to your saved progress.", 3000);
}

/* (documented in ui_internal.h) */
void incognito_cb(lv_event_t *e)
{
    (void)e;
    if (!is_stats_db_ready()) {
        sudoku_ui_notice("Incognito needs sudoku.db on a microSD card.", 3000);
        return;
    }
    lv_obj_t *m;
    if (is_stats_db_incognito()) {
        m = make_msgbox("Leave incognito?",
                        "Everything played since incognito started is forgotten: solves, history, achievements, "
                        "puzzles made, and the game in progress. You go back to where you were before.");
        msgbox_button(m, "Stay", mbox_close_cb, false);
        msgbox_button(m, "Leave", incognito_leave_cb, true);
    } else {
        m = make_msgbox("Incognito",
                        "A fresh start: no solves, history or achievements, and what you play is forgotten when you "
                        "leave incognito (or switch off). Your progress is kept for when you're back. Settings and "
                        "players are still saved. Screenshots, videos and changes to the card's files are off "
                        "meanwhile.");
        msgbox_button(m, "Cancel", mbox_close_cb, false);
        msgbox_button(m, "Start", incognito_start_cb, true);
    }
}
