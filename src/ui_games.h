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
 * @brief A card per mini game, two across (Four in a row: @ref ui_four; Reversi: @ref ui_reversi; Mines:
 *        @ref ui_mines; Pairs: @ref ui_pairs; Nonogram: @ref ui_nono; Dots and Boxes: @ref ui_dots; Sliding
 *        tiles: @ref ui_slide), and a line saying nothing is kept. A game left half-played says so on its card.
 * @{
 */

/** @brief What each game's card runs when tapped. */
typedef struct {
    lv_event_cb_t four;                 /**< Four in a row's */
    lv_event_cb_t reversi;              /**< Reversi's */
    lv_event_cb_t mines;                /**< Mines' */
    lv_event_cb_t pairs;                /**< Pairs' */
    lv_event_cb_t nono;                 /**< Nonogram's */
    lv_event_cb_t dots;                 /**< Dots and Boxes' */
    lv_event_cb_t slide;                /**< Sliding tiles' */
} games_ui_cbs_t;

/**
 * @brief Builds the page into an empty screen. Can be called again after a theme change (the caller
 *        deletes the old screen).
 * @param[in] scr      the screen
 * @param[in] back_cb  runs on the back button
 * @param[in] cbs      runs on each game's card
 */
void games_ui_create(lv_obj_t *scr, lv_event_cb_t back_cb, const games_ui_cbs_t *cbs);
/**
 * @brief The page is loaded: the cards' lines brought up to date.
 */
void games_ui_refresh(void);

/** @} */

#ifdef __cplusplus
}
#endif
