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
 *        tiles: @ref ui_slide; Lights Out: @ref ui_lights; Five in a row: @ref ui_five; Mancala: @ref ui_mancala; Checkers: @ref ui_checkers; Sea battle: @ref ui_sea; Morris: @ref ui_morris; Peg solitaire: @ref ui_peg) in a list that scrolls, and a line saying nothing is kept. A game left half-played says so on its card.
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
    lv_event_cb_t lights;               /**< Lights Out's */
    lv_event_cb_t five;                 /**< Five in a row's */
    lv_event_cb_t mancala;              /**< Mancala's */
    lv_event_cb_t checkers;             /**< Checkers' */
    lv_event_cb_t sea;                  /**< Sea battle's */
    lv_event_cb_t morris;               /**< Morris' */
    lv_event_cb_t peg;                  /**< Peg solitaire's */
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

/** @brief Where a mini game's dump goes (devctl "mini": serial_printf()). */
typedef void (*games_dump_fn)(const char *fmt, ...);
/**
 * @brief A mini game's dump's TAP line: the screen point of its first cell's centre, and the steps to the next
 *        column and the next row (from the cells' own places).
 * @param[in] out  where it goes
 * @param[in] cell  the first cell (row 0, column 0)
 * @param[in] right  the cell to its right (NULL: one column)
 * @param[in] down  the cell under it (NULL: one row)
 */
void games_dump_tap(games_dump_fn out, lv_obj_t *cell, lv_obj_t *right, lv_obj_t *down);
/**
 * @brief An opponent tab's name, for a dump.
 * @param[in] mode  0 two players, 1..3 the board at Easy..Hard
 * @return "2p", "easy", "medium" or "hard"
 */
const char *games_mode_name(int mode);

/** @} */

#ifdef __cplusplus
}
#endif
