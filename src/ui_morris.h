/**
 * @file ui_morris.h
 * @ingroup ui_morris
 * @brief The Nine Men's Morris screen (Home > Games > Morris).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_morris Nine Men's Morris screen
 * @ingroup topic_games
 * @brief The board (three squares, one inside another), each side's pieces still to place beside it (white's on
 *        the left, black's on the right). Tap an empty point to place a piece; once all are placed, tap one of
 *        your pieces (the points it can go to show a dot), then one of those. A mill just made rings the other
 *        side's pieces that can be taken: tap one. Pieces slide from the hand or along the lines; a piece taken
 *        shrinks away. Tabs pick the opponent: 2 players on the one board, or the board itself at Easy, Medium
 *        or Hard (it plays black; its search runs in a task on core 0, so the screen keeps going). Undo takes
 *        back the last move (against the board: back to your turn); New game starts again, the other colour
 *        beginning. Nothing is kept: the game stays in RAM only (left and come back to; gone at power off).
 *        Changing the opponent starts a new game. The rules and the board's player: @ref morris_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void morris_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves) runs only while shown.
 * @param[in] shown  true: loaded
 */
void morris_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a move made, not finished): for the Games list.
 * @return true if so
 */
bool is_morris_in_progress(void);
/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        7 x 7 grid the points sit on, top to bottom: w b a piece, . an empty point, - no point), a TAP line
 *        (where the grid's top left place is on the screen, the steps to the next); nothing the screen doesn't
 *        show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void morris_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
