/**
 * @file ui_pairs.h
 * @ingroup ui_pairs
 * @brief The Pairs screen (Home > Games > Pairs).
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>
#include "ui_games.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_pairs Pairs screen
 * @ingroup topic_games
 * @brief Cards face down; a tap turns one over (a short turn-over animation). Two that match stay up; two
 *        that differ turn back after a moment, or at the next tap. Tabs pick the size (4 x 4, 5 x 4,
 *        6 x 5, 8 x 6, 10 x 6, 10 x 7); the person button switches between one player (counting moves) and two taking turns (a
 *        match plays again; the most pairs wins). Each game's faces are emoji of one group, taking turns:
 *        animals, food, faces, activities, travel (with no emoji in the flash, coloured symbols). Nothing
 *        is kept: the game stays in RAM only. The rules: @ref pairs_core.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen; the game carries on).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 */
void pairs_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb);
/**
 * @brief The page is left: two cards that differ, still up, turn back.
 * @param[in] shown  true: loaded
 */
void pairs_ui_set_shown(bool shown);
/**
 * @brief A game is going on (a card turned, not finished): for the Games list.
 * @return true if so
 */
bool is_pairs_in_progress(void);

/**
 * @brief The game as text, for scripts (devctl "mini"): a MINI line (the game and its state), ROW lines (the
 *        board, top to bottom), a TAP line (where its first cell is on the screen, the steps to the next);
 *        nothing the screen doesn't show. The format: docs/devctl-protocol.md.
 * @param[in] out  where the lines go
 */
void pairs_ui_dump(games_dump_fn out);

/** @} */

#ifdef __cplusplus
}
#endif
