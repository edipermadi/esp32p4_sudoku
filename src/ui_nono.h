/**
 * @file ui_nono.h
 * @ingroup ui_nono
 * @brief The Nonogram screen (Home > Games > Nonogram).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_nono Nonogram screen
 * @ingroup topic_games
 * @brief The grid with its clues: a tap fills a cell (or empties a filled one), and a drag along a row or
 *        column does the same to every cell it passes. The cross button switches to marking cells known to
 *        be empty. A line whose filled cells match its clue has its clue dimmed; every line matching solves
 *        it, and the picture is shown on its own. Tabs pick the size (5 x 5 to 15 x 15); each picture is
 *        made in a task on core 0. The clock counts while the page is shown. Nothing is kept: the puzzle
 *        stays in RAM only. The rules and the pictures: @ref nono_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the puzzle carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void nono_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is shown or left: the clock runs only while it's shown.
 * @param[in] shown  true: loaded
 */
void nono_ui_set_shown(bool shown);
/**
 * @brief A puzzle is going on (a cell marked, not solved): for the Games list.
 * @return true if so
 */
bool is_nono_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void nono_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
