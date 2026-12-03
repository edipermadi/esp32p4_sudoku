/**
 * @file ui_games.h
 * @ingroup ui_games
 * @brief The Games screen (Home > Games): the mini games, nothing of them kept.
 */
#pragma once
#include <stdbool.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_games Games screen
 * @ingroup topic_games
 * @brief A card per mini game (Four in a row: @ref ui_four; Reversi: @ref ui_reversi; Mines: @ref ui_mines; Pairs: @ref ui_pairs), and a line saying
 *        nothing is kept. A game left half-played says so on its card.
 * @{
 */

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 * @param[in] four_cb  runs on Four in a row's card
 * @param[in] reversi_cb  runs on Reversi's card
 * @param[in] mines_cb  runs on Mines' card
 * @param[in] pairs_cb  runs on Pairs' card
 */
void games_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, lv_event_cb_t four_cb, lv_event_cb_t reversi_cb,
                     lv_event_cb_t mines_cb, lv_event_cb_t pairs_cb);
/**
 * @brief The page is loaded: the cards' lines brought up to date.
 */
void games_ui_refresh(void);

/** @} */

#ifdef __cplusplus
}
#endif
