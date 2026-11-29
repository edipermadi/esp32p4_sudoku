/**
 * @file plays_search_core.h
 * @ingroup plays_search_core
 * @brief The Gameplays screen's search: the words a recorded solve is found by. Plain C, without LVGL (the PC
 *        tests build it); the database's worker matches them (stats_db_query_plays()).
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup plays_search_core Gameplays search core
 * @ingroup gameplays_core
 * @brief What a recorded solve is found by in the Gameplays search: who played, the puzzle's name, its variant
 *        and level, and the day it was solved.
 * @{
 */

/** @brief What a recorded solve is made of, as sudoku.db has it (the text fields may be NULL or ""). */
typedef struct {
    const char *player;                 /**< who played */
    uint16_t puzzle;                    /**< the puzzle id */
    int variant;                        /**< a puzzle made on the board: sudoku_variant_t; else -1 */
    int level;                          /**< ... its gen_level_t, -1 none */
    const char *source;                 /**< ... typed in: its source ("My puzzles") */
    int number;                         /**< ... and its number there */
    const char *day;                    /**< ... a daily puzzle: its day, 'YYYY-MM-DD' */
    const char *import_name;            /**< an imported puzzle: its collection */
    int import_number;                  /**< ... and its number there (1..) */
    int64_t finished_at;                /**< solved, Unix time (local), 0 unknown */
    uint32_t flags;                     /**< GAME_FLAG_* (store.h) */
} plays_row_words_t;

/**
 * @brief The words a recorded solve is found by, as one line: the player, the puzzle's name ("Gnome 2 #14",
 *        "variant-examples #85", "Daily Killer Hard, 18 Nov", "New #3"), its variant and level ("Toroidal Sudoku
 *        Hard"), the day solved ("Sat 28 Nov 2026") and "no notes" for the no-notes challenge.
 * @param[in] w    the solve
 * @param[out] buf  gets the line
 * @param[in] n    its size
 */
void plays_search_text(const plays_row_words_t *w, char *buf, size_t n);
/**
 * @brief Does a recorded solve match a search (is_search_match() on plays_search_text())?
 * @param[in] query  what was typed
 * @param[in] w      the solve
 * @return true if every word typed is in its words
 */
bool is_plays_search_match(const char *query, const plays_row_words_t *w);

/** @} */

#ifdef __cplusplus
}
#endif
