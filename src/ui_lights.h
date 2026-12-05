/**
 * @file ui_lights.h
 * @ingroup ui_lights
 * @brief The Lights Out screen (Home > Games > Lights Out).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_lights Lights Out screen
 * @ingroup topic_games
 * @brief The grid of lights; tapping a cell switches it and its four neighbours. A light on glows yellow.
 *        Tabs pick the size (3 x 3 to 7 x 7); the lightbulb rings a cell of the fewest presses that clear the
 *        grid from here; ↺ starts the same deal again; ⟳ deals a new one. Above the grid: the clock (from the
 *        first press, while the page is shown), the presses against the fewest the deal needs, the lights
 *        on. Nothing is kept: the game stays in RAM only. The rules and the deal: @ref lights_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void lights_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is shown or left: the clock runs only while it's shown.
 * @param[in] shown  true: loaded
 */
void lights_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a cell pressed, not cleared): for the Games list.
 * @return true if so
 */
bool is_lights_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void lights_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
