/**
 * @file ui_slide.h
 * @ingroup ui_slide
 * @brief The Sliding tiles screen (Home > Games > Sliding tiles).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_slide Sliding tiles screen
 * @ingroup topic_games
 * @brief The numbered tiles in their frame; tapping a tile in the space's row or column slides it (and those
 *        between) toward the space. A tile in its place is drawn in the accent colour. Tabs pick the size
 *        (3 x 3, 4 x 4, 5 x 5); the clock starts at the first slide and counts while the page is shown.
 *        Nothing is kept: the puzzle stays in RAM only. The rules and the shuffle: @ref slide_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the puzzle carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void slide_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is shown or left: the clock runs only while it's shown.
 * @param[in] shown  true: loaded
 */
void slide_ui_set_shown(bool shown);
/**
 * @brief A puzzle is going on (a tile slid, not solved): for the Games list.
 * @return true if so
 */
bool is_slide_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void slide_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
