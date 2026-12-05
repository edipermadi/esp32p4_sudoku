/**
 * @file ui_reversi.h
 * @ingroup ui_reversi
 * @brief The Reversi screen (Home > Games > Reversi).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_reversi Reversi screen
 * @ingroup topic_games
 * @brief The 8x8 board; a tap on a square marked with a dot plays there, and the discs it traps flip (a
 *        short turn-over animation). Tabs pick the opponent: 2 players on the one board, or the board
 *        itself at Easy, Medium or Hard (its search runs in a task on core 0). Against the board you play
 *        black first, and New game swaps the colours; Undo takes back to your last turn. The disc counts
 *        and whose turn it is (or who has to pass) are above the board. Nothing is kept: the game stays in
 *        RAM only. The rules and the board's player: @ref reversi_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void reversi_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves) runs only while shown.
 * @param[in] shown  true: loaded
 */
void reversi_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a move made, not finished): for the Games list.
 * @return true if so
 */
bool is_reversi_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void reversi_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
