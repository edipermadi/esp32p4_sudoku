/**
 * @file ui_dots.h
 * @ingroup ui_dots
 * @brief The Dots and Boxes screen (Home > Games > Dots and Boxes).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_dots Dots and Boxes screen
 * @ingroup topic_games
 * @brief The dots; a tap between two of them draws the line nearest it, in the player's colour (the
 *        latest drawn thicker). A box won is filled in its winner's colour. Tabs pick the opponent: two
 *        players, or the board at Easy, Medium or Hard (its lines searched in a task on core 0, each shown
 *        after a moment); the size button picks 3 x 3, 4 x 4 or 5 x 5 boxes. Undo takes back a line
 *        (against the board: back to your turn before your last line); New game lets the other player
 *        begin. Nothing is kept: the game stays in RAM only. The rules and the board's player:
 *        @ref dots_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void dots_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is shown or left: the board plays only while it's shown.
 * @param[in] shown  true: loaded
 */
void dots_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a line drawn, not over): for the Games list.
 * @return true if so
 */
bool is_dots_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void dots_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
