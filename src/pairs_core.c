/**
 * @file pairs_core.c
 * @ingroup pairs_core
 * @brief Pairs without LVGL: a shuffled deal, and the rules of turning cards over.
 */
#include "pairs_core.h"
#include <string.h>

/** each size's columns and rows */
static const uint8_t SIZE[6][2] = {{4, 4}, {5, 4}, {6, 5}, {8, 6}, {10, 6}, {10, 7}};

/**
 * @brief A small random number generator (xorshift32).
 * @param[in,out] s  its state (not 0)
 * @return the next number
 */
static uint32_t rnd(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* (documented in pairs_core.h) */
void pairs_init(pairs_t *g, pairs_level_t level, int players, int pool, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    const int lv = level >= PAIRS_SMALL && level <= PAIRS_FULL ? (int)level : PAIRS_SMALL;
    g->level = (uint8_t)lv;
    g->cols = SIZE[lv][0];
    g->rows = SIZE[lv][1];
    g->players = (uint8_t)(players == 2 ? 2 : 1);
    g->up[0] = g->up[1] = -1;
    const int n = g->cols * g->rows, pairs = n / 2;
    if (pool < pairs) {
        pool = pairs;
    }
    if (pool > 255) {
        pool = 255;
    }
    seed = seed ? seed : 0x9E3779B9u;
    uint8_t chosen[256] = {0};
    for (int p = 0; p < pairs;) {                   /* the faces: distinct, from the pool */
        const int f = (int)(rnd(&seed) % (uint32_t)pool);
        if (!chosen[f]) {
            chosen[f] = 1;
            g->face[2 * p] = g->face[2 * p + 1] = (uint8_t)f;
            p++;
        }
    }
    for (int i = n - 1; i > 0; i--) {               /* shuffled (Fisher-Yates) */
        const int j = (int)(rnd(&seed) % (uint32_t)(i + 1));
        const uint8_t t = g->face[i];
        g->face[i] = g->face[j];
        g->face[j] = t;
    }
    for (int i = 0; i < n; i++) {
        g->owner[i] = -1;
    }
}

/* (documented in pairs_core.h) */
int pairs_cards(const pairs_t *g)
{
    return g->cols * g->rows;
}

/* (documented in pairs_core.h) */
bool is_pairs_done(const pairs_t *g)
{
    return g->found == pairs_cards(g) / 2;
}

/* (documented in pairs_core.h) */
bool is_pairs_up(const pairs_t *g, int card)
{
    return card >= 0 && card < pairs_cards(g) && (g->owner[card] >= 0 || card == g->up[0] || card == g->up[1]);
}

/* (documented in pairs_core.h) */
bool pairs_hide(pairs_t *g)
{
    if (g->up[1] < 0) {
        return false;                       /* (a move half made, or none: nothing to turn back) */
    }
    g->up[0] = g->up[1] = -1;
    if (g->players == 2) {
        g->turn ^= 1;
    }
    return true;
}

/* (documented in pairs_core.h) */
pairs_flip_t pairs_flip(pairs_t *g, int card)
{
    if (card < 0 || card >= pairs_cards(g) || is_pairs_done(g) || is_pairs_up(g, card)) {
        return PAIRS_NONE;
    }
    pairs_hide(g);                          /* (two that differ, still up: back down first) */
    if (g->up[0] < 0) {
        g->up[0] = (int8_t)card;
        return PAIRS_FIRST;
    }
    g->up[1] = (int8_t)card;
    g->moves++;
    const int a = g->up[0];
    if (g->face[a] != g->face[card]) {
        return PAIRS_MISS;
    }
    g->owner[a] = g->owner[card] = (int8_t)g->turn;
    g->score[g->turn]++;
    g->found++;
    g->up[0] = g->up[1] = -1;               /* (a match: the same player goes again) */
    return PAIRS_MATCH;
}

/* (documented in pairs_core.h) */
int pairs_winner(const pairs_t *g)
{
    return g->score[0] > g->score[1] ? 0 : g->score[1] > g->score[0] ? 1 : 2;
}
