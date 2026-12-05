/**
 * @file ui_checkers.h
 * @ingroup ui_checkers
 * @brief The Checkers screen (Home > Games > Checkers).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_checkers Checkers screen
 * @ingroup topic_games
 * @brief The board (8 x 8, red along the bottom): tap one of your pieces to pick it (the squares it can go to
 *        show a dot), then one of those; a piece slides there hop by hop, the pieces it jumps taken off on the
 *        way. Tabs pick the opponent: 2 players on the one board, or the board itself at Easy, Medium or Hard
 *        (it plays white; its search runs in a task on core 0, so the screen keeps going). Undo takes back the
 *        last move (against the board: back to your turn); New game starts again, the other colour beginning.
 *        Nothing is kept: no statistics, and the game in progress stays in RAM only (left and come back to;
 *        gone at power off). Changing the opponent starts a new game. The rules and the board's player:
 *        @ref checkers_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void checkers_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves) runs only while shown.
 * @param[in] shown  true: loaded
 */
void checkers_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a move made, not finished): for the Games list.
 * @return true if so
 */
bool is_checkers_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom: r R red man, king, w W white, . empty), a TAP line (where its top left square is
 *        on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void checkers_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
