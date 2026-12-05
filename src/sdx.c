/**
 * @file sdx.c
 * @brief The .sdx puzzle format: a line read into its fields, and written back.
 */
#include "sdx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/**
 * @brief A name (any case) or its number.
 * @param[in] s  the text
 * @param[in] name  a name by number
 * @param[in] n  the names
 * @return the number; -1: neither
 */
/** @brief a name (any case) or its number; -1: neither */
static int name_index(const char *s, const char *(*name)(int), int n)
{
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(s, name(i))) {
            return i;
        }
    }
    char *end;
    long v = strtol(s, &end, 10);
    return *s && !*end && v >= 0 && v < n ? (int)v : -1;
}

/* (documented in sdx.h) */
bool sdx_parse(char *line, sdx_puzzle_t *p)
{
    memset(p, 0, sizeof(*p));
    p->regions = p->cages = p->marks = p->thermos = "";
    const char *fld[7] = {0};
    int nf = 0;
    if (!strchr(line, '|')) {                       /* just the givens (an .sdm line): Classic, no level */
        while (*line == ' ' || *line == '\t') {
            line++;
        }
        if (strlen(line) < 81) {
            return false;
        }
        char after = line[81];
        if ((after >= '0' && after <= '9') || after == '.') {
            return false;    /* (more than 81 cells) */
        }
        line[81] = 0;
        for (int i = 0; i < 81; i++) {
            if (line[i] >= 'a' && line[i] <= 'z') {
                return false;    /* (packed givens only in a full line) */
            }
        }
        fld[0] = "Classic";
        fld[1] = "";
        fld[2] = line;
        nf = 3;
    } else {
        for (char *q = line; nf < 7;) {
            fld[nf++] = q;
            char *bar = strchr(q, '|');
            if (!bar) {
                break;
            }
            *bar = 0;
            q = bar + 1;
        }
    }
    for (int i = nf; i < 7; i++) {
        fld[i] = "";
    }
    p->variant = name_index(fld[0], variant_name, VAR_COUNT);
    if (p->variant < 0) {
        return false;
    }
    if (!fld[1][0] || !strcmp(fld[1], "-")) {
        p->level = -1;
    } else if ((p->level = name_index(fld[1], gen_level_name, GEN_LEVELS)) < 0) {
        return false;
    }
    int c = 0;                                      /* digits, 0 or . = one empty cell, a-z = 1-26 of them */
    for (const char *q = fld[2]; *q; q++) {
        if (*q >= '1' && *q <= '9') {
            if (c >= 81) {
                return false;
            }
            p->givens[c++] = (uint8_t)(*q - '0');
        } else if (*q == '0' || *q == '.') {
            if (c >= 81) {
                return false;
            }
            p->givens[c++] = 0;
        } else if (*q >= 'a' && *q <= 'z') {
            int run = *q - 'a' + 1;
            if (c + run > 81) {
                return false;
            }
            while (run--) {
                p->givens[c++] = 0;
            }
        } else {
            return false;
        }
    }
    if (c != 81) {
        return false;
    }
    p->regions = fld[3];
    p->cages = fld[4];
    p->marks = fld[5];
    p->thermos = fld[6];
    return true;
}

/* (documented in sdx.h) */
bool sdx_geom(const sdx_puzzle_t *p, sudoku_geom_t *out)
{
    switch (p->variant) {
    case VAR_JIGSAW:
    case VAR_JIG5:
    case VAR_JIG6:
    case VAR_JIG7:
    case VAR_JIG8:
    case VAR_TORUS:
    case VAR_JIGX: {
        uint8_t reg[81];
        if (strlen(p->regions) != 81) {
            return false;
        }
        for (int i = 0; i < 81; i++) {
            if (p->regions[i] < '0' || p->regions[i] > '8') {
                return false;
            }
            reg[i] = (uint8_t)(p->regions[i] - '0');
        }
        return sudoku_geom_jigsaw_of(p->variant, reg, out);
    }
    case VAR_KILLER:
    case VAR_SUMLESS:
        return sudoku_geom_killer_text(p->cages, out);
    case VAR_PRODUCT:
        return sudoku_geom_product_text(p->cages, out);
    case VAR_CALC:
        return sudoku_geom_calc_text(p->cages, out);
    case VAR_DOUBLER:
        return sudoku_geom_doubler_text(p->cages, out);
    case VAR_REGIONS:
        return sudoku_geom_regions_text(p->cages, out);
    case VAR_QUAD:
        return sudoku_geom_quad_text(p->cages, out);   /* (its circles go where cages do) */
    case VAR_DIFF:
        return sudoku_geom_diff_text(p->cages, out);   /* (and Difference Dots' dots) */
    case VAR_PRODDOT:
        return sudoku_geom_prod_text(p->cages, out);   /* (and Product Dots') */
    case VAR_RATIO:
        return sudoku_geom_ratio_text(p->cages, out);  /* (and Ratio Dots') */
    case VAR_MATHRAX:
        return sudoku_geom_mathrax_text(p->cages, out);   /* (and Mathrax's) */
    case VAR_EVENODD:
    case VAR_CONSEC:
    case VAR_KROPKI:
    case VAR_XV:
    case VAR_GT:
    case VAR_FORTRESS:
    case VAR_DIAGCONSEC:
    case VAR_PRIME:
    case VAR_CIRCLES:
    case VAR_HILO:
    case VAR_MINMAX:
        return strlen(p->marks) == 81 && sudoku_geom_marks(p->variant, p->marks, out);
    case VAR_THERMO:
    case VAR_ARROW:
    case VAR_RENBAN:
    case VAR_WHISPER:
    case VAR_PALINDROME:
    case VAR_WPAL:
    case VAR_REGIONSUM:
    case VAR_ZIPPER:
    case VAR_BETWEEN:
    case VAR_ENTROPIC:
    case VAR_MODULAR:
    case VAR_DUTCH:
    case VAR_PARITY:
    case VAR_KLINE:
    case VAR_SLOW:
    case VAR_NABNER:
    case VAR_LOCKOUT:
    case VAR_DARROW:
    case VAR_TEN:
    case VAR_PILL:
    case VAR_AVG:
    case VAR_SEQ:
    case VAR_SAMEDIFF:
        return sudoku_geom_lines_text(p->variant, p->thermos, out);   /* (lines go in thermos) */
    case VAR_SANDWICH:
        return sudoku_geom_sandwich_text(p->marks, out);
    case VAR_SKY:
        return sudoku_geom_sky_text(p->marks, out);            /* (its clues go in marks) */
    case VAR_XSUM:
        return sudoku_geom_xsum_text(p->marks, out);           /* (its clues go in marks too) */
    case VAR_PSKY:
        return sudoku_geom_psky_text(p->marks, out);
    case VAR_NROOMS:
        return sudoku_geom_nroom_text(p->marks, out);          /* (and Numbered Rooms') */
    case VAR_SKYSUM:
        return sudoku_geom_skysum_text(p->marks, out);         /* (and Sum Skyscrapers') */
    case VAR_B9:
        return sudoku_geom_b9_text(p->marks, out);             /* (and Before Nine's) */
    case VAR_N9:
        return sudoku_geom_n9_text(p->marks, out);             /* (and Next to Nine's) */
    case VAR_BATTEN:
        return sudoku_geom_batten_text(p->marks, out);         /* (Battenburg's marks) */
    case VAR_CLOCK:
        return sudoku_geom_clock_text(p->marks, out);          /* (Clockface's circles) */
    case VAR_BF:
        return sudoku_geom_bf_text(p->marks, out);             /* (Battlefield's clues go in marks) */
    case VAR_S9:
        return sudoku_geom_s9_text(p->marks, out);             /* (Search Nine's arrows go in marks) */
    case VAR_CLONE:
        return sudoku_geom_clone_text(p->cages, out);          /* (its areas where cages go) */
    case VAR_FRAME:
        return sudoku_geom_frame_text(p->marks, out);          /* (and Frame's) */
    case VAR_OUTSIDE:
        return sudoku_geom_outside_text(p->marks, out);        /* (and Outside Sudoku's) */
    case VAR_ROSSINI:
        return sudoku_geom_rossini_text(p->marks, out);        /* (and Rossini's arrows) */
    case VAR_LK:
        return sudoku_geom_lk_text(p->cages, out);             /* (its sums where cages go) */
    default: {
        if (p->variant < 0 || p->variant >= VAR_COUNT) {
            return false;
        }
        memcpy(out, sudoku_geom(p->variant), sizeof(*out));
        return true;
    }
    }
}

/* (documented in sdx.h) */
int sdx_pack_givens(const uint8_t givens[81], char *out, size_t n)
{
    size_t k = 0;
    for (int i = 0; i < 81;) {
        if (k + 1 >= n) {
            return -1;
        }
        if (givens[i]) {
            out[k++] = (char)('0' + givens[i++]);
            continue;
        }
        int run = 0;
        while (i < 81 && !givens[i] && run < 26) {
            run++;
            i++;
        }
        out[k++] = (char)('a' + run - 1);
    }
    out[k] = 0;
    return (int)k;
}

/* (documented in sdx.h) */
int sdx_format(int variant, int level, const uint8_t givens[81], const char *regions, const char *cages,
               const char *marks, const char *thermos, bool pack, char *out, size_t n)
{
    char giv[82], lv[4] = "-";
    if (pack) {
        if (sdx_pack_givens(givens, giv, sizeof(giv)) < 0) {
            return -1;
        }
    } else {
        for (int i = 0; i < 81; i++) {
            giv[i] = (char)('0' + givens[i]);
        }
        giv[81] = 0;
    }
    if (level >= 0 && level < GEN_LEVELS) {
        snprintf(lv, sizeof(lv), "%d", level);
    }
    int len = snprintf(out, n, "%d|%s|%s|%s|%s|%s|%s", variant, lv, giv, regions ? regions : "", cages ? cages : "",
                       marks ? marks : "", thermos ? thermos : "");
    if (len < 0 || (size_t)len >= n) {
        return -1;
    }
    while (len && out[len - 1] == '|') {
        out[--len] = 0;    /* the empty fields at the end */
    }
    return len;
}
