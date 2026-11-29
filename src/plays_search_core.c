/**
 * @file plays_search_core.c
 * @ingroup plays_search_core
 * @brief The Gameplays screen's search: the words a recorded solve is found by (plays_search_core.h).
 */
#include "plays_search_core.h"
#include "daily_core.h"
#include "generator.h"
#include "puzzles.h"
#include "search_core.h"
#include "store.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

/**
 * @brief The puzzle's name, as the list shows it (puzzle_name_from()'s rules, from the solve's fields).
 * @param[in] w    the solve
 * @param[out] buf  gets it
 * @param[in] n    its size
 */
static void plays_puzzle_words(const plays_row_words_t *w, char *buf, size_t n)
{
    if (w->import_name && w->import_name[0]) {      /* imported: "Collection #12" */
        snprintf(buf, n, "%s #%d", w->import_name, w->import_number);
    } else if (w->source && w->source[0]) {         /* typed in: "My puzzles #3" */
        snprintf(buf, n, "%s #%d", w->source, w->number);
    } else if (w->day && w->day[0]) {               /* "Daily Killer Hard, 18 Nov" */
        struct tm tm = {0};
        char when[16] = "", kind[32];
        if (sscanf(w->day, "%d-%d-%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday) == 3) {
            tm.tm_year -= 1900;
            tm.tm_mon -= 1;
            strftime(when, sizeof(when), "%d %b", &tm);
        }
        daily_kind_text(w->variant, w->level, kind, sizeof(kind));
        snprintf(buf, n, "Daily %s, %s", kind, when);
    } else if (puzzle_is_generated(w->puzzle)) {    /* made with New puzzle: "New #3" */
        const unsigned g = w->puzzle >= PUZZLE_GEN_RAM_BASE ? (unsigned)(w->puzzle - PUZZLE_GEN_RAM_BASE + 1)
                           : (unsigned)(w->puzzle - PUZZLE_GEN_BASE);
        snprintf(buf, n, "New #%u", g);
    } else {                                        /* built in: "Gnome 2 #14" */
        const int c = puzzle_collection_of(w->puzzle);
        snprintf(buf, n, "%s #%u", puzzle_collection(c)->name, (unsigned)(w->puzzle - puzzle_collection(c)->first + 1));
    }
}

/* (documented in plays_search_core.h) */
void plays_search_text(const plays_row_words_t *w, char *buf, size_t n)
{
    char name[96], when[32] = "";
    plays_puzzle_words(w, name, sizeof(name));
    if (w->finished_at) {
        const time_t t = (time_t)w->finished_at;
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(when, sizeof(when), "%a %d %b %Y", &tm);
    }
    const bool made = w->variant >= 0 && w->variant < VAR_COUNT;
    snprintf(buf, n, "%s %s %s %s %s%s", w->player ? w->player : "", name, made ? variant_name(w->variant) : "Classic",
             made && w->level >= 0 && w->level < GEN_LEVELS ? gen_level_name(w->level) : "", when,
             w->flags & GAME_FLAG_NO_NOTES ? " no notes" : "");
}

/* (documented in plays_search_core.h) */
bool is_plays_search_match(const char *query, const plays_row_words_t *w)
{
    char text[256];
    plays_search_text(w, text, sizeof(text));
    return is_search_match(query, text);
}
