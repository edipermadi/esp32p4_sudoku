/**
 * @file ui_sea.h
 * @ingroup ui_sea
 * @brief The Sea battle screen (Home > Games > Sea battle).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_sea Sea battle screen
 * @ingroup topic_games
 * @brief The board's waters, a big 10 x 10 grid: tap a cell to fire at it (a dot for a miss, a cross for a hit;
 *        a ship sunk shows dark, and the water round it is marked). Your own fleet, placed at random, is in the
 *        small grid beside it, with the board's shots at it; under that, the board's ships still to sink. You
 *        fire first, then the board, in turn. Tabs pick the board's aim: Easy, Medium or Hard. Shuffle places
 *        your fleet again (before the first shot); New game places both again. Nothing is kept: no statistics,
 *        and the game in progress stays in RAM only (left and come back to; gone at power off). Changing the
 *        level starts a new game. The rules and the board's gunner: @ref sea_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void sea_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the board's moves) runs only while shown.
 * @param[in] shown  true: loaded
 */
void sea_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a shot fired, not finished): for the Games list.
 * @return true if so
 */
bool is_sea_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board's waters as you know them: . not fired at, o miss, x hit, # sunk, - water by a sunk ship), OWN
 *        lines (your grid the same way, s your ship not hit), a TAP line (where the first cell of the board's
 *        waters is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void sea_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
