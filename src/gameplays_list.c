/**
 * @file gameplays_list.c
 * @ingroup gameplays_list
 * @brief The Gameplays list's data: its pages of recorded solves, and opening one.
 */
#include "gameplays_list.h"
#include "replay_video.h"
#include "esp_heap_caps.h"
#include <stdio.h>
#include <string.h>

static int pl_offset;                               /**< the page shown's first row */
static int pl_total;                                /**< rows in all */
static int pl_rows;                                 /**< rows on the page shown */
static int64_t pl_row_solve[STATS_MAX_DAY_ROWS];    /**< each row's solves.id */
static char pl_query[GAMEPLAYS_QUERY_LEN + 1];      /**< the search ("": none) */

/* (documented in gameplays_list.h) */
bool gameplays_ask(int offset)
{
    if (!is_stats_db_ready()) {
        pl_total = 0;
        return false;
    }
    stats_db_query_plays(offset < 0 ? 0 : offset, pl_query, 0, 0);
    return true;
}

/* (documented in gameplays_list.h) */
bool gameplays_page(int dir)
{
    const int offset = pl_offset + dir * STATS_MAX_DAY_ROWS;
    if (!is_stats_db_ready() || offset < 0 || (dir > 0 && offset >= pl_total)) {
        return false;
    }
    /* without a search, from the page shown's edge row (by id: as quick at the end as at the start); back to the
     * first page: from the top, so games solved meanwhile show too */
    const int64_t edge = dir > 0 ? pl_row_solve[pl_rows - 1] : pl_row_solve[0];
    const bool keyset = !is_gameplays_search() && offset > 0 && pl_rows > 0 && edge > 0;
    stats_db_query_plays(offset, pl_query, keyset ? edge : 0, keyset ? dir : 0);
    return true;
}

/* (documented in gameplays_list.h) */
bool gameplays_end(bool last)
{
    if (!is_stats_db_ready()) {
        return false;
    }
    if (!last) {
        stats_db_query_plays(0, pl_query, 0, 0);
    } else if (is_gameplays_search()) {             /* (a search reads every match anyway: by offset) */
        stats_db_query_plays(pl_total > 0 ? (pl_total - 1) / STATS_MAX_DAY_ROWS * STATS_MAX_DAY_ROWS : 0,
                             pl_query, 0, 0);
    } else {
        stats_db_query_plays(0, pl_query, 0, 2);
    }
    return true;
}

/* (documented in gameplays_list.h) */
void gameplays_set_query(const char *query)
{
    while (query && *query == ' ') {
        query++;
    }
    snprintf(pl_query, sizeof(pl_query), "%s", query ? query : "");
    for (size_t n = strlen(pl_query); n && pl_query[n - 1] == ' '; n--) {
        pl_query[n - 1] = 0;                        /* (no spaces at the end either) */
    }
}

/* (documented in gameplays_list.h) */
const char *gameplays_query(void)
{
    return pl_query;
}

/* (documented in gameplays_list.h) */
bool is_gameplays_search(void)
{
    return pl_query[0] != 0;
}

/* (documented in gameplays_list.h) */
const stats_plays_t *gameplays_take(void)
{
    static stats_plays_t *p;                        /* PSRAM: internal RAM is tight */
    if (!p) {
        p = heap_caps_malloc(sizeof(*p), MALLOC_CAP_SPIRAM);
    }
    if (!p || !stats_db_take_plays(p)) {
        return NULL;
    }
    pl_offset = p->offset;
    pl_total = p->total;
    pl_rows = p->n;
    for (int i = 0; i < p->n; i++) {
        pl_row_solve[i] = p->rows[i].solve_id;
    }
    return p;
}

/* (documented in gameplays_list.h) */
int gameplays_offset(void)
{
    return pl_offset;
}

/* (documented in gameplays_list.h) */
bool is_gameplays_newer(void)
{
    return pl_offset > 0;
}

/* (documented in gameplays_list.h) */
bool is_gameplays_older(void)
{
    return pl_offset + STATS_MAX_DAY_ROWS < pl_total;
}

/* (documented in gameplays_list.h) */
void gameplays_open(int i, bool to_video)
{
    if (i < 0 || i >= STATS_MAX_DAY_ROWS || !pl_row_solve[i] || is_replay_busy()) {
        return;
    }
    replay_set_want_export(to_video);
    stats_db_query_replay(pl_row_solve[i]);
}
