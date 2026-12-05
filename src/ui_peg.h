/**
 * @file ui_peg.h
 * @ingroup ui_peg
 * @brief The Peg solitaire screen (Home > Games > Peg solitaire).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_peg Peg solitaire screen
 * @ingroup topic_games
 * @brief The cross-shaped board of 33 holes. Tap a peg to pick it (the holes it can jump to show a dot), then
 *        one of those: it slides over the peg next to it, which goes. Tabs pick the starting pattern (Cross,
 *        Plus, Fireplace, Pyramid, Arrow, Full); the lightbulb finds a jump that still leads to one peg in the
 *        centre (searched in a task on core 0), or says there's none from here; Undo takes back jumps, one at a
 *        time, back to the start; Restart sets the pattern up again. Nothing is kept: the game stays in RAM
 *        only (left and come back to; gone at power off). The rules and the solver: @ref peg_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void peg_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is loaded or left: its timer (the hint's search) runs only while shown.
 * @param[in] shown  true: loaded
 */
void peg_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a jump made, not finished): for the Games list.
 * @return true if so
 */
bool is_peg_in_progress(void);
/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        7 x 7 square, top to bottom: o a peg, . an empty hole, - no hole), a TAP line (where its top left place
 *        is on the screen, the steps to the next); nothing the screen doesn't show. The format:
 *        docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void peg_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
