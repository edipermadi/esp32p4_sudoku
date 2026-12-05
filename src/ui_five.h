/**
 * @file ui_five.h
 * @ingroup ui_five
 * @brief The Five in a row screen (Home > Games > Five in a row).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_five Five in a row screen
 * @ingroup topic_games
 * @brief The board (15 x 15 points on a wooden board, drawn by hand in one object). The points are close
 *        together for a finger, so a stone takes two taps: the first marks the point (a see-through stone),
 *        a tap on the mark puts the stone down, a tap elsewhere moves the mark. Tabs pick the opponent:
 *        2 players on the one board, or the board itself at Easy, Medium or Hard (it plays white; its search
 *        runs in a task on core 0, so the screen keeps going). Undo takes back the last move (against the
 *        board: back to your turn); New game starts again, the other colour beginning. The last stone has a
 *        red dot, a winning line a ring round each stone. Nothing is kept: the game in progress stays in RAM
 *        only (left and come back to; gone at power off). Changing the opponent starts a new game. The rules
 *        and the board's player: @ref five_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void five_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves) runs only while shown.
 * @param[in] shown  true: loaded
 */
void five_ui_set_shown(bool shown);
/**
 * @brief A game is going on (stones on the board, not finished): for the Games list.
 * @return true if so
 */
bool is_five_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void five_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
