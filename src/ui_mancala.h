/**
 * @file ui_mancala.h
 * @ingroup ui_mancala
 * @brief The Mancala screen (Home > Games > Mancala).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_mancala Mancala screen
 * @ingroup topic_games
 * @brief The board (drawn by hand in one object): player 1's row along the bottom with its store on the right, player
 *        2's (the board's) along the top with its store on the left, the seeds as marbles in shaded hollows and each
 *        pit's count (on a blue pill for player 1's, red for player 2's). Each row is named with its player's emoji
 *        (the board's a robot, a person's a random face), the player to move's bright. Tapping a pit of your row sows
 *        it; a hand (drawn: a person's, or a metal one for the board) grabs its seeds in a fist and goes round opening
 *        over each pit to drop one, then a capture or the end's sweep. A dropdown picks the rules (Kalah with 4 or 6
 *        seeds, or the empty capture; Oware). Tabs pick the opponent: 2 players on the one board, or the board itself
 *        at Easy, Medium or Hard (its search runs in a task on core 0, so the screen keeps going). Undo takes back the
 *        last move (against the board: back to your turn); New game starts again, the other player beginning. Nothing
 *        is kept: the game stays in RAM only. The rules and the board's player: @ref mancala_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void mancala_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves, the sowing) runs only while shown.
 * @param[in] shown  true: loaded
 */
void mancala_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a move made, not finished): for the Games list.
 * @return true if so
 */
bool is_mancala_in_progress(void);
/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void mancala_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
