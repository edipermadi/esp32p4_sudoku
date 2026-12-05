/**
 * @file ui_mines.h
 * @ingroup ui_mines
 * @brief The Mines screen (Home > Games > Mines).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_mines Mines screen
 * @ingroup topic_games
 * @brief The grid; a tap opens a cell, a long press puts a flag on it or takes it off (the flag button
 *        swaps the two), a tap on a number whose flags are all placed opens its other neighbours. Tabs
 *        pick the size: Easy, Medium, Hard. The first tap is always safe and opens an area, and every grid
 *        can be cleared by logic alone (the deal, in a task on core 0, is checked by a solver). The
 *        lightbulb shows a cell the open numbers prove safe. Above the grid: the mines left to flag, the
 *        time, and how it's going. Nothing is kept: no times, no statistics; the game in progress stays in
 *        RAM only. The rules and the deal: @ref mines_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void mines_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the clock, the deal) runs only while shown, and the clock
 *        only counts then.
 * @param[in] shown  true: loaded
 */
void mines_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a cell opened, not finished): for the Games list.
 * @return true if so
 */
bool is_mines_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void mines_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
