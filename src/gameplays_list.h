/**
 * @file gameplays_list.h
 * @ingroup gameplays_list
 * @brief The Gameplays list's data: its pages of recorded solves, and opening one.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "stats_db.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup gameplays_list Gameplays list
 * @ingroup gameplays_core
 * @brief Every solve with a move log, newest first, a page of STATS_MAX_DAY_ROWS at a time from
 *        sudoku.db; a row opens its replay (or exports it as a video).
 * @{
 */

#define GAMEPLAYS_QUERY_LEN 32          /**< a search's length at most, in characters */

/**
 * @brief Asks sudoku.db for a page: of every recorded solve, or of those the search matches
 *        (gameplays_set_query()).
 * @param[in] offset  its first row (\<0: 0)
 * @return false without sudoku.db (the list then has no rows)
 */
bool gameplays_ask(int offset);
/**
 * @brief Asks sudoku.db for the page before or after the one shown (Newer, Older): without a search, the rows next to
 *        the page's edge row by id, so a page far down costs no more than the first.
 * @param[in] dir  -1 newer, +1 older
 * @return false without sudoku.db, or when there's no such page
 */
bool gameplays_page(int dir);
/**
 * @brief Asks sudoku.db for the first page (the newest) or the last one (the oldest): ⏮ and ⏭. The last page, without a
 *        search, is read from the oldest end by id, as cheap as the first.
 * @param[in] last  true: the last page
 * @return false without sudoku.db
 */
bool gameplays_end(bool last);
/**
 * @brief Sets the search the next pages are of: every word must be in a solve's player, puzzle name, variant,
 *        level or day ("ana killer", "nov 2026", "gnome 2"); spaces at either end go.
 * @param[in] query  what was typed (NULL or "": no search, every solve)
 */
void gameplays_set_query(const char *query);
/**
 * @brief The search the pages are of.
 * @return it ("": none)
 */
const char *gameplays_query(void);
/**
 * @brief Whether the pages are a search's.
 * @return true: a search is on
 */
bool is_gameplays_search(void);
/**
 * @brief The page sudoku.db answered with; the list's place and rows follow it.
 * @return it, or NULL if none arrived since the last call
 */
const stats_plays_t *gameplays_take(void);
/**
 * @brief The page shown's first row.
 * @return its place, 0..
 */
int gameplays_offset(void);
/**
 * @brief Whether there's a newer page (before this one).
 * @return true: there is
 */
bool is_gameplays_newer(void);
/**
 * @brief Whether there's an older page (after this one).
 * @return true: there is
 */
bool is_gameplays_older(void);
/**
 * @brief Opens a row's solve: its replay, or a video of it. Nothing while a video is being
 *        made, or for a row without a solve.
 * @param[in] i         the row on the page shown
 * @param[in] to_video  true: export it as an MP4 instead of showing it
 */
void gameplays_open(int i, bool to_video);

/** @} */

#ifdef __cplusplus
}
#endif
