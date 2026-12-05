/**
 * @file ui_four.h
 * @ingroup ui_four
 * @brief The Four in a row screen (Home > Games > Four in a row).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_four Four in a row screen
 * @ingroup topic_games
 * @brief The board (seven columns of six), a tap on a column drops a disc into it. Tabs pick the opponent:
 *        2 players on the one board, or the board itself at Easy, Medium or Hard (it plays yellow; its
 *        search runs in a task on core 0, so the screen keeps going). Undo takes back the last move (against
 *        the board: back to your turn); New game starts again, the other colour beginning. Nothing is
 *        kept: no statistics, and the game in progress stays in RAM only (left and come back to; gone at
 *        power off). Changing the opponent starts a new game. The rules and the board's player:
 *        @ref four_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void four_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves, the falling disc) runs only while shown.
 * @param[in] shown  true: loaded
 */
void four_ui_set_shown(bool shown);
/**
 * @brief A game is going on (discs on the board, not finished): for the Games list.
 * @return true if so
 */
bool is_four_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void four_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
