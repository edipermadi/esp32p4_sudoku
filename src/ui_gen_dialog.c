/**
 * @file ui_gen_dialog.c
 * @ingroup ui_game
 * @brief The New puzzle dialog: the variants in four tabs (Grids, Marks, Lines, Clues) that scroll when they hold
 *        more than seven rows, a search across them all (the magnifier), what each is, the levels.
 */
#include "ui_internal.h"
#include "search_core.h"

/* this file's own functions, in any order */
static void gen_levels_update(void);
static void gen_pick_close(void);
static void gen_level_cb(lv_event_t *e);
static void gen_var_cb(lv_event_t *e);
static void gen_cat_cb(lv_event_t *e);
static void gen_scroll_cb(lv_event_t *e);
static void gen_search_cb(lv_event_t *e);
static void gen_search_done(const char *text);
static void gen_search_show(void);
static void gen_cancel_cb(lv_event_t *e);
static void gen_backdrop_cb(lv_event_t *e);

static lv_obj_t *gen_pick;                          /**< the level dialog */
static lv_obj_t *gen_pick_desc;                     /**< its line about the variant chosen */
static int gen_pick_var = VAR_CLASSIC;              /**< variant chosen there (kept until power-off) */

#define GEN_CATS     4                  /**< the dialog's tabs */
#define GEN_CAT_MAX  48                 /**< the most variants a tab can list (it scrolls past seven rows) */
#define GEN_CAT_END  0xFF               /**< after a tab's last variant */
#define GEN_ROW_H    38                 /**< a row of variant buttons: its height */
#define GEN_ROW_GAP  6                  /**< and the gap between rows */
#define GEN_ROWS_SHOWN 7                /**< rows in view; more scroll */
#define GEN_QUERY_LEN 24                /**< the longest search */

/** @brief the New puzzle dialog's tabs: their names */
static const char *const GEN_CAT_NAMES[GEN_CATS] = {"Grids", "Marks", "Lines", "Clues"};
/** @brief each tab's variants, in button order: the grids and their extra regions; marks and rules
 * between cells; lines; clues (cages, and sums or counts outside the grid). Each tab runs from the easiest,
 * top left, to the hardest, bottom right: the familiar rules and those marked on the board first, those where
 * a missing mark says something, and the less familiar kinds, later. */
static const uint8_t GEN_CAT_VARS[GEN_CATS][GEN_CAT_MAX + 1] = {
    {
        VAR_KIDS, VAR_MINI, VAR_MINI8, VAR_CLASSIC, VAR_CENTERDOT, VAR_GIRANDOLA, VAR_ASTERISK, VAR_X, VAR_HYPER, VAR_PERCENT, VAR_REGIONS,
        VAR_DISJOINT, VAR_CLONE, VAR_JIG5, VAR_JIG6, VAR_JIG7, VAR_JIG8, VAR_JIGSAW, VAR_JIGX, VAR_TORUS, VAR_PSYM, VAR_MAGIC, VAR_ANTIDIAG, VAR_159, VAR_ARGYLE, GEN_CAT_END
    },
    {
        VAR_EVENODD, VAR_PRIME, VAR_HILO, VAR_CONSEC, VAR_GT, VAR_FORTRESS, VAR_MINMAX, VAR_QUAD, VAR_MATHRAX, VAR_XV, VAR_KROPKI, VAR_DIFF, VAR_PRODDOT, VAR_RATIO,
        VAR_KING, VAR_KNIGHT, VAR_CHESS, VAR_MIRACLE, VAR_AQ9, VAR_S9, VAR_FLATMATES, VAR_QUADRO, VAR_BATTEN, VAR_CLOCK, VAR_CIRCLES, VAR_DIAGCONSEC, VAR_NONCONSEC, VAR_ANTIXV, VAR_DIAGNC,
        GEN_CAT_END
    },
    {
        VAR_THERMO, VAR_SLOW, VAR_ARROW, VAR_AVG, VAR_PILL, VAR_PALINDROME, VAR_WPAL, VAR_RENBAN, VAR_PARITY, VAR_KLINE, VAR_WHISPER, VAR_DUTCH, VAR_DARROW,
        VAR_REGIONSUM, VAR_ZIPPER, VAR_SEQ, VAR_SAMEDIFF, VAR_NABNER, VAR_BETWEEN, VAR_LOCKOUT, VAR_TEN, VAR_ENTROPIC, VAR_MODULAR, GEN_CAT_END
    },
    {
        VAR_KILLER, VAR_DOUBLER, VAR_FRAME, VAR_OUTSIDE, VAR_SKY, VAR_LK, VAR_PRODUCT, VAR_CALC, VAR_SANDWICH, VAR_ROSSINI, VAR_XSUM,
        VAR_B9, VAR_N9, VAR_BF, VAR_PSKY, VAR_SKYSUM, VAR_NROOMS, VAR_SUMLESS, GEN_CAT_END
    },
};
/** @brief each variant's button text (shorter than variant_name() where four across need it) */
static const char *const GEN_VAR_LABEL[VAR_COUNT] = {
    [VAR_CLASSIC] = "Classic", [VAR_X] = "X-Sudoku", [VAR_MINI] = "Mini 6x6", [VAR_MINI8] = "Mini 8x8", [VAR_JIG7] = "Jigsaw 7x7", [VAR_JIG5] = "Jigsaw 5x5", [VAR_JIG6] = "Jigsaw 6x6", [VAR_JIG8] = "Jigsaw 8x8", [VAR_HYPER] = "Hyper",
    [VAR_JIGSAW] = "Jigsaw", [VAR_TORUS] = "Toroidal", [VAR_KILLER] = "Killer", [VAR_KNIGHT] = "Anti-Knight", [VAR_EVENODD] = "Even-Odd", [VAR_PRIME] = "Prime", [VAR_CIRCLES] = "Circles", [VAR_HILO] = "High-Low",
    [VAR_KLINE] = "Kropki Lines", [VAR_DIFF] = "Difference", [VAR_PRODDOT] = "Product Dots", [VAR_MIRACLE] = "Miracle",
    [VAR_SAMEDIFF] = "Same Diff.", [VAR_ANTIXV] = "Anti-XV", [VAR_JIGX] = "Jigsaw X", [VAR_RATIO] = "Ratio Dots",
    [VAR_CONSEC] = "Consecutive", [VAR_THERMO] = "Thermo", [VAR_SANDWICH] = "Sandwich", [VAR_KIDS] = "Kids 4x4",
    [VAR_KING] = "Anti-King", [VAR_NONCONSEC] = "Non-Consec.", [VAR_DISJOINT] = "Disjoint", [VAR_ASTERISK] = "Asterisk",
    [VAR_KROPKI] = "Kropki", [VAR_XV] = "XV", [VAR_GT] = "Greater-Than", [VAR_QUAD] = "Quadruple", [VAR_ARROW] = "Arrow",
    [VAR_RENBAN] = "Renban", [VAR_WHISPER] = "Whispers", [VAR_SKY] = "Skyscraper", [VAR_LK] = "Little Killer",
    [VAR_PALINDROME] = "Palindrome", [VAR_WPAL] = "Weak Pal.", [VAR_REGIONSUM] = "Region Sum", [VAR_XSUM] = "X-Sums", [VAR_ZIPPER] = "Zipper",
    [VAR_FRAME] = "Frame", [VAR_BETWEEN] = "Between", [VAR_ENTROPIC] = "Entropic", [VAR_MODULAR] = "Modular",
    [VAR_CENTERDOT] = "Center Dot", [VAR_OUTSIDE] = "Outside", [VAR_ROSSINI] = "Rossini", [VAR_DIAGNC] = "Diagonal NC",
    [VAR_DUTCH] = "Dutch", [VAR_PARITY] = "Parity", [VAR_SLOW] = "Slow Thermo", [VAR_FORTRESS] = "Fortress", [VAR_MINMAX] = "Min/Max",
    [VAR_ARGYLE] = "Argyle", [VAR_NABNER] = "Nabner", [VAR_NROOMS] = "Numbered", [VAR_SKYSUM] = "Sum Sky",
    [VAR_LOCKOUT] = "Lockout", [VAR_SUMLESS] = "Sumless", [VAR_DARROW] = "Double Arrow",
    [VAR_DIAGCONSEC] = "Diagonal C.", [VAR_TEN] = "10 Lines", [VAR_GIRANDOLA] = "Girandola",
    [VAR_159] = "159 Sudoku", [VAR_PRODUCT] = "Product", [VAR_CALC] = "Calcudoku", [VAR_REGIONS] = "Extra Regions",
    [VAR_ANTIDIAG] = "Anti-Diagonal", [VAR_PILL] = "Pill Arrow", [VAR_PSKY] = "Odd/Even Sky",
    [VAR_CHESS] = "Chess", [VAR_MAGIC] = "Magic Square", [VAR_AVG] = "Average", [VAR_FLATMATES] = "Flatmates",
    [VAR_MATHRAX] = "Mathrax", [VAR_PSYM] = "Point Sym.", [VAR_B9] = "Before Nine",
    [VAR_QUADRO] = "Quadro", [VAR_AQ9] = "Anti-Queen 9", [VAR_N9] = "Next to Nine", [VAR_CLONE] = "Clone",
    [VAR_S9] = "Search Nine", [VAR_BF] = "Battlefield", [VAR_SEQ] = "Sequence", [VAR_BATTEN] = "Battenburg", [VAR_PERCENT] = "Percent", [VAR_CLOCK] = "Clockface",
    [VAR_DOUBLER] = "Doublers",
};
/** @brief each tab's variant picked last (the one a tab opens on; kept until power-off) */
static uint8_t gen_cat_pick[GEN_CATS] = {VAR_CLASSIC, VAR_KNIGHT, VAR_THERMO, VAR_KILLER};
static int gen_pick_cat;                            /**< the tab shown (kept until power-off) */
static lv_obj_t *gen_var_bm;                        /**< the variant buttons of the tab shown (or the search's) */
static lv_obj_t *gen_var_box;                       /**< the box they scroll in */
static lv_obj_t *gen_tabs;                          /**< the tabs */
static lv_obj_t *gen_search_btn;                    /**< the magnifier (lit while a search's results show) */
static uint8_t gen_shown[VAR_COUNT];                /**< the variants in the buttons, in order */
static int gen_shown_n;                             /**< how many */
static char gen_query[GEN_QUERY_LEN + 1];           /**< the search on now ("": the tab shows) */
static bool is_gen_none;                            /**< a search found nothing: no variant chosen, no level */
/** each variant's rules in a sentence (New puzzle's dialog) */
static const char *const GEN_VAR_DESC[VAR_COUNT] = {
    [VAR_CLASSIC] = "9x9: rows, columns and 3x3 boxes hold 1-9 once each.",
    [VAR_X] = "9x9, and the two tinted diagonals also hold 1-9 once each.",
    [VAR_MINI] = "6x6 with 2x3 boxes: rows, columns and boxes hold 1-6 once each.",
    [VAR_MINI8] = "8x8 with 2x4 boxes: rows, columns and boxes hold 1-8 once each.",
    [VAR_JIG7] = "7x7 with seven irregular regions (thick borders); rows, columns and regions hold 1-7 once each.",
    [VAR_JIG5] = "5x5 with five irregular regions (thick borders); rows, columns and regions hold 1-5 once each.",
    [VAR_JIG6] = "6x6 with six irregular regions (thick borders); rows, columns and regions hold 1-6 once each.",
    [VAR_JIG8] = "8x8 with eight irregular regions (thick borders); rows, columns and regions hold 1-8 once each.",
    [VAR_HYPER] = "9x9, and the four tinted 3x3 windows also hold 1-9 once each.",
    [VAR_PERCENT] = "9x9, and the tinted anti-diagonal and two 3x3 windows (a % sign) also hold 1-9.",
    [VAR_JIGSAW] = "9x9 with nine irregular regions (thick borders) instead of boxes; each holds 1-9 once.",
    [VAR_JIGX] = "9x9 Jigsaw, and the two tinted diagonals also hold 1-9 once each.",
    [VAR_TORUS] = "9x9 Jigsaw on a torus: a region may run off one edge and on at the other (thin frame there).",
    [VAR_KILLER] = "9x9 with cages (dashed): a cage's digits add up to its sum, none repeated. Few or no givens.",
    [VAR_KNIGHT] = "9x9, and two cells a chess knight's move apart never hold the same digit.",
    [VAR_EVENODD] = "9x9: shaded cells hold an even digit, cells with a ring an odd one.",
    [VAR_PRIME] = "9x9: shaded cells hold a prime (2 3 5 7), cells with a ring a digit that isn't one.",
    [VAR_CIRCLES] = "9x9 with circles: a digit in a circle is how many circles hold that digit.",
    [VAR_HILO] = "9x9: shaded cells hold a low digit (1-4), cells with a ring a high one (6-9).",
    [VAR_KLINE] = "9x9 with magenta lines: neighbours along a line are 1 apart or one is double the other.",
    [VAR_RATIO] = "9x9 with black dots: a dot's N says one digit is N times the other; no dot says nothing.",
    [VAR_DIFF] = "9x9 with dots: a dot's number is how far apart its two cells are (plain: 1); no dot: not 1.",
    [VAR_CONSEC] = "9x9: a bar joins every two side-by-side cells whose digits are 1 apart; no bar, they aren't.",
    [VAR_THERMO] = "9x9 with thermometers: along each one, the digits rise from the round bulb.",
    [VAR_SANDWICH] = "9x9: the number by each row and column is the sum of the digits between its 1 and its 9.",
    [VAR_KIDS] = "4x4 for kids, with big digits: rows, columns and 2x2 boxes hold 1-4 once each. Easy or Medium.",
    [VAR_KING] = "9x9, and two cells that touch, also corner to corner, never hold the same digit.",
    [VAR_NONCONSEC] = "9x9: two side-by-side cells never hold digits 1 apart (no 4 next to a 5).",
    [VAR_ANTIXV] = "9x9: two side-by-side cells never add up to 5 or 10 (no 1 next to a 4 or a 9).",
    [VAR_DISJOINT] = "9x9, and the cells in the same place in each 3x3 box also hold 1-9 once each.",
    [VAR_ASTERISK] = "9x9, and the nine tinted cells of the asterisk also hold 1-9 once each.",
    [VAR_KROPKI] = "9x9: a white dot joins digits 1 apart, a black dot a digit and its double; no dot, neither.",
    [VAR_XV] = "9x9: X joins two cells that add up to 10, V two that add up to 5; no mark, neither.",
    [VAR_GT] = "9x9: in each box, the signs between side-by-side cells say which digit is bigger.",
    [VAR_QUAD] = "9x9: a circle where four cells meet lists digits that are among those four cells.",
    [VAR_ARROW] = "9x9 with arrows: the digits along each shaft add up to the digit in its circle.",
    [VAR_RENBAN] = "9x9 with purple lines: each line's digits are a run of consecutive digits, in any order.",
    [VAR_WHISPER] = "9x9 with green lines (German Whispers): neighbours along a line differ by 5 or more.",
    [VAR_SKY] = "9x9: a clue by a row or column is how many buildings are seen from there (taller ones hide shorter).",
    [VAR_LK] = "9x9: a clue with an arrow outside the grid is the sum of the digits along that diagonal.",
    [VAR_PALINDROME] = "9x9 with grey lines: each line reads the same from both ends.",
    [VAR_WPAL] = "9x9 with olive lines: cells mirrored about a line's middle are both odd or both even.",
    [VAR_REGIONSUM] = "9x9 with blue lines: a line's digits add up to the same in each box it passes through.",
    [VAR_XSUM] = "9x9: a clue by a row or column is the sum of its first X digits, X being the first digit.",
    [VAR_ZIPPER] = "9x9 with pink lines: cells the same distance from a line's middle add up to the same total.",
    [VAR_FRAME] = "9x9: a clue by a row or column is the sum of the first three digits from there.",
    [VAR_BETWEEN] = "9x9: the digits on a line between two circles lie between the circles' digits.",
    [VAR_ENTROPIC] = "9x9 with orange lines: any three cells in a row on one hold a low, a middle and a high digit.",
    [VAR_MODULAR] = "9x9 with teal lines: any three cells in a row on one hold one each of 147, 258 and 369.",
    [VAR_CENTERDOT] = "9x9, and the nine tinted box centres also hold 1-9 once each.",
    [VAR_OUTSIDE] = "9x9: a clue by a row or column lists digits that are among its first three cells.",
    [VAR_ROSSINI] = "9x9: an arrow by a row or column: its first three digits rise that way; no arrow: they don't.",
    [VAR_DIAGNC] = "9x9: two cells that touch at a corner never hold digits 1 apart.",
    [VAR_DUTCH] = "9x9 with amber lines (Dutch Whispers): neighbours along a line differ by 4 or more.",
    [VAR_PARITY] = "9x9 with red lines: neighbours along a line are one odd and one even digit.",
    [VAR_NABNER] = "9x9 with brown lines: no two digits on a line are the same or 1 apart.",
    [VAR_NROOMS] = "9x9 with clues outside: a clue is the digit in the X-th cell, X being the first digit.",
    [VAR_SKYSUM] = "9x9 with clues outside: the sum of the buildings seen from there (taller ones hide the rest).",
    [VAR_LOCKOUT] = "9x9 with lines: the end diamonds are 4+ apart, the digits between outside their range.",
    [VAR_SUMLESS] = "9x9 with cages (dashed) without sums: no digit repeats in a cage.",
    [VAR_DARROW] = "9x9 with blue lines: the two end circles add up to the digits between them.",
    [VAR_DIAGCONSEC] = "9x9 with corner marks: marked corner neighbours are 1 apart, unmarked ones aren't.",
    [VAR_TEN] = "9x9 with green lines: each splits into runs of cells that add up to 10.",
    [VAR_GIRANDOLA] = "9x9, and the nine tinted pinwheel cells also hold 1-9 once each.",
    [VAR_CHESS] = "9x9: no repeat a knight's move apart, nor in cells that touch (Anti-Knight and Anti-King).",
    [VAR_MAGIC] = "9x9, and the tinted centre box is a magic square: its lines add up to 15.",
    [VAR_AVG] = "9x9 with teal lines: the circled digit is the average of the line's other digits.",
    [VAR_ANTIDIAG] = "9x9, and each tinted long diagonal holds at most three different digits.",
    [VAR_N9] = "9x9 with clues outside: the digits right beside the row's or column's 9.",
    [VAR_CLONE] = "9x9 with shaded areas: two of one letter have the same shape and the same digits.",
    [VAR_QUADRO] = "9x9: every 2x2 block of cells holds an odd and an even digit.",
    [VAR_AQ9] = "9x9: no two 9s share a diagonal, of any length.",
    [VAR_BATTEN] = "9x9: a mark where four cells meet: odd and even checkered; no mark: they aren't.",
    [VAR_CLOCK] = "9x9: round a white circle the digits rise clockwise, round a black one anticlockwise.",
    [VAR_SEQ] = "9x9 with indigo lines: along each, the digits go up or down by the same step.",
    [VAR_BF] = "9x9 with clues outside: the sum where a line's first X and last Y cells overlap, or between them.",
    [VAR_S9] = "9x9 with arrows in cells: the cell's digit is how many cells away the 9 is that way.",
    [VAR_PSYM] = "9x9: two cells mirrored through the centre add up to 10 (the tinted centre is 5).",
    [VAR_B9] = "9x9 with clues outside: the sum of the digits from there up to the 9.",
    [VAR_FLATMATES] = "9x9: every 5 has a 1 right above it or a 9 right below it (or both).",
    [VAR_MATHRAX] = "9x9 with circles: both diagonal pairs of the four cells make the clue (9+, 2-, 12x, 3/, E, O).",
    [VAR_PILL] = "9x9 with arrows: the two cells in a pill, read as a number, are the sum of the shaft.",
    [VAR_PSKY] = "9x9 with clues outside: a ringed clue counts the odd buildings seen, a shaded one the even.",
    [VAR_159] = "9x9: in each row, the digits in columns 1, 5 and 9 say where its 1, 5 and 9 are.",
    [VAR_PRODUCT] = "9x9 with cages (dashed): a cage's digits multiply to its number, none repeated. Up to Hard.",
    [VAR_CALC] = "9x9 with cages (dashed): a cage's digits make its number by its sign (plus, minus, times, divide).",
    [VAR_DOUBLER] = "9x9 Killer: one cell per row, column and box counts twice in its cage's sum. Find them.",
    [VAR_REGIONS] = "9x9 with a few shaded regions: no digit repeats in a region.",
    [VAR_SLOW] = "9x9 with thermometers: the digits rise from the bulb, or stay the same where they may.",
    [VAR_FORTRESS] = "9x9: each grey cell holds a bigger digit than every white cell side by side with it.",
    [VAR_MINMAX] = "9x9: a grey cell is bigger than each cell beside it, a blue cell smaller; signs show it.",
    [VAR_MIRACLE] = "9x9: Chess Sudoku and Non-Consecutive at once; a handful of digits fix the whole grid.",
    [VAR_SAMEDIFF] = "9x9 with lines: along each, every two neighbours are the same distance apart.",
    [VAR_PRODDOT] = "9x9 with dots: a dot's number is its two cells multiplied; no dot says nothing.",
    [VAR_ARGYLE] = "9x9, and no digit repeats along any of the eight diagonal lines of the argyle pattern.",
};
static lv_obj_t *gen_lvl_btn[GEN_LEVELS];          /**< the level buttons (Kids 4x4: Hard and Expert off) */

/** @brief Hard and Expert need techniques a 4x4 board never calls for: off for Kids 4x4 */
static void gen_levels_update(void)
{
    for (int lv = 0; lv < GEN_LEVELS; lv++) {
        if (gen_lvl_btn[lv]) {
            lv_obj_set_state(gen_lvl_btn[lv], LV_STATE_DISABLED,
                             is_gen_none || lv > (int)sudoku_top_level(gen_pick_var));
        }
    }
}

/**
 * @brief Closes New puzzle's dialog.
 */
static void gen_pick_close(void)
{
    if (gen_pick) {
        lv_msgbox_close_async(gen_pick);
    }
    gen_pick = NULL;
}

/**
 * @brief A level picked: makes the puzzle.
 * @param[in] e  the event (user data: the level)
 */
static void gen_level_cb(lv_event_t *e)
{
    int level = (int)(intptr_t)lv_event_get_user_data(e);
    gen_pick_close();
    gen_start(gen_pick_var, level);
}

/**
 * @brief The tab a variant is in.
 * @param[in] var  the variant
 * @return its tab (0: not in any)
 */
static int gen_cat_of(int var)
{
    for (int c = 0; c < GEN_CATS; c++) {
        for (int i = 0; GEN_CAT_VARS[c][i] != GEN_CAT_END; i++) {
            if (GEN_CAT_VARS[c][i] == var) {
                return c;
            }
        }
    }
    return 0;
}

/**
 * @brief A variant picked: the levels it has.
 * @param[in] e  the event
 */
static void gen_var_cb(lv_event_t *e)
{
    lv_obj_t *bm = lv_event_get_target_obj(e);
    uint32_t sel = lv_buttonmatrix_get_selected_button(bm);
    if (sel == LV_BUTTONMATRIX_BUTTON_NONE || sel >= (uint32_t)gen_shown_n) {
        return;
    }
    gen_pick_var = gen_shown[sel];
    gen_cat_pick[gen_cat_of(gen_pick_var)] = (uint8_t)gen_pick_var;
    lv_label_set_text(gen_pick_desc, GEN_VAR_DESC[gen_pick_var]);
    gen_levels_update();
}

/**
 * @brief The box of variant buttons scrolled: the button under the finger isn't picked when it lifts.
 * @param[in] e  the event
 */
static void gen_scroll_cb(lv_event_t *e)
{
    (void)e;
    lv_buttonmatrix_set_selected_button(gen_var_bm, LV_BUTTONMATRIX_BUTTON_NONE);
}

/**
 * @brief Shows variants in the buttons, rows of four that scroll past seven, with gen_pick_var checked (and
 *        scrolled into view) if it's among them.
 * @param[in] vars  the variants, in order
 * @param[in] n     how many (0: an empty box)
 */
static void gen_grid_show(const uint8_t *vars, int n)
{
    static const char *map[VAR_COUNT + VAR_COUNT / 4 + 8];   /* the labels, a "\n" after each row of four */
    const int rows = n > 0 ? (n + 3) / 4 : 1;
    int k = 0, picked = -1;
    gen_shown_n = n;
    for (int i = 0; i < rows * 4; i++) {
        if (i < n) {
            gen_shown[i] = vars[i];
            if (vars[i] == gen_pick_var) {
                picked = i;
            }
        }
        map[k++] = i < n ? GEN_VAR_LABEL[vars[i]] : " ";   /* (" ": the last row's rest, hidden below) */
        if (i % 4 == 3 && i + 1 < rows * 4) {
            map[k++] = "\n";
        }
    }
    map[k] = "";
    lv_buttonmatrix_set_map(gen_var_bm, map);
    lv_buttonmatrix_clear_button_ctrl_all(gen_var_bm, LV_BUTTONMATRIX_CTRL_HIDDEN | LV_BUTTONMATRIX_CTRL_CHECKED);
    /* (picked when the finger lifts, not when it lands: a drag to scroll picks nothing, gen_scroll_cb()) */
    lv_buttonmatrix_set_button_ctrl_all(gen_var_bm, LV_BUTTONMATRIX_CTRL_CHECKABLE | LV_BUTTONMATRIX_CTRL_CLICK_TRIG);
    for (int i = n; i < rows * 4; i++) {
        lv_buttonmatrix_set_button_ctrl(gen_var_bm, (uint32_t)i, LV_BUTTONMATRIX_CTRL_HIDDEN);
    }
    if (picked >= 0) {
        lv_buttonmatrix_set_button_ctrl(gen_var_bm, (uint32_t)picked, LV_BUTTONMATRIX_CTRL_CHECKED);
    }
    lv_obj_set_height(gen_var_bm, rows * GEN_ROW_H + (rows - 1) * GEN_ROW_GAP);
    lv_obj_update_layout(gen_var_box);
    int y = 0;                                      /* the checked row in view: a row above it shows too */
    if (picked >= 0 && picked / 4 >= GEN_ROWS_SHOWN) {
        y = (picked / 4 - GEN_ROWS_SHOWN + 2) * (GEN_ROW_H + GEN_ROW_GAP);
    }
    lv_obj_scroll_to_y(gen_var_box, y, LV_ANIM_OFF);
}

/**
 * @brief Shows a tab's variants in the variant buttons, with its last pick checked (and chosen); ends a search.
 * @param[in] cat  the tab
 */
static void gen_cat_show(int cat)
{
    int n = 0;
    while (n < GEN_CAT_MAX && GEN_CAT_VARS[cat][n] != GEN_CAT_END) {
        n++;
    }
    gen_query[0] = 0;
    is_gen_none = false;
    lv_obj_set_state(gen_search_btn, LV_STATE_CHECKED, false);
    lv_buttonmatrix_clear_button_ctrl_all(gen_tabs, LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_buttonmatrix_set_button_ctrl(gen_tabs, (uint32_t)cat, LV_BUTTONMATRIX_CTRL_CHECKED);
    gen_pick_cat = cat;
    gen_pick_var = gen_cat_pick[cat];
    gen_grid_show(GEN_CAT_VARS[cat], n);
    lv_label_set_text(gen_pick_desc, GEN_VAR_DESC[gen_pick_var]);
    gen_levels_update();
}

/**
 * @brief Shows the variants of every tab that match the search (gen_query): by their button's name, their full
 *        name, their tab and their rules (is_search_match(): "dots", "jigsaw", "sum lines"). The variant chosen
 *        stays if it's among them, else the first one is chosen; none: no level to tap.
 */
static void gen_search_show(void)
{
    static const char *const CAT_WORDS[GEN_CATS] = {"Grids", "Marks", "Lines", "Clues"};
    uint8_t found[VAR_COUNT];
    int n = 0;
    bool is_kept = false;
    char query[GEN_QUERY_LEN + 1];                  /* a plural's "s" off ("dots": "dot" finds Kropki's "a white dot") */
    snprintf(query, sizeof query, "%s", gen_query);
    for (char *w = query; *w;) {
        size_t len = strcspn(w, " ");
        if (len > 3 && (w[len - 1] == 's' || w[len - 1] == 'S') && w[len - 2] != 's' && w[len - 2] != 'S') {
            memmove(w + len - 1, w + len, strlen(w + len) + 1);
            len--;
        }
        w += len;
        w += strspn(w, " ");
    }
    for (int c = 0; c < GEN_CATS; c++) {
        for (int i = 0; GEN_CAT_VARS[c][i] != GEN_CAT_END; i++) {
            const int v = GEN_CAT_VARS[c][i];
            char words[512];
            snprintf(words, sizeof words, "%s %s %s %s", GEN_VAR_LABEL[v], variant_name(v), CAT_WORDS[c],
                     GEN_VAR_DESC[v]);
            if (n < VAR_COUNT && is_search_match(query, words)) {
                is_kept |= v == gen_pick_var;
                found[n++] = (uint8_t)v;
            }
        }
    }
    lv_buttonmatrix_clear_button_ctrl_all(gen_tabs, LV_BUTTONMATRIX_CTRL_CHECKED);   /* (no tab: the results) */
    lv_obj_set_state(gen_search_btn, LV_STATE_CHECKED, true);
    is_gen_none = n == 0;
    if (n > 0 && !is_kept) {
        gen_pick_var = found[0];
        gen_cat_pick[gen_cat_of(gen_pick_var)] = (uint8_t)gen_pick_var;
    }
    gen_grid_show(found, n);
    if (is_gen_none) {
        lv_label_set_text_fmt(gen_pick_desc, "No variant matches \"%s\". Tap a tab to see them all.", gen_query);
    } else {
        lv_label_set_text(gen_pick_desc, GEN_VAR_DESC[gen_pick_var]);
    }
    gen_levels_update();
}

/**
 * @brief The search box's Search: the variants that match (nothing typed: back to the tab).
 * @param[in] text  what was typed
 */
static void gen_search_done(const char *text)
{
    if (!gen_pick) {                                /* (the dialog went meanwhile) */
        return;
    }
    while (*text == ' ') {
        text++;
    }
    if (!*text) {
        gen_cat_show(gen_pick_cat);
        return;
    }
    snprintf(gen_query, sizeof gen_query, "%s", text);
    gen_search_show();
}

/**
 * @brief The magnifier: a box to type a search in, holding the one on now.
 * @param[in] e  the event
 */
static void gen_search_cb(lv_event_t *e)
{
    (void)e;
    nd_open_ex("Search variants", gen_query, "Name or rule: dots, jigsaw, sum", GEN_QUERY_LEN, "Search",
               gen_search_done);
}

/**
 * @brief A tab tapped: its variants shown (a search on: ends it, even on the tab shown before).
 * @param[in] e  the event (the tabs' button matrix)
 */
static void gen_cat_cb(lv_event_t *e)
{
    uint32_t sel = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(e));
    if (sel < GEN_CATS && ((int)sel != gen_pick_cat || gen_query[0])) {
        gen_cat_show((int)sel);
    }
}

/**
 * @brief Cancel.
 * @param[in] e  the event
 */
static void gen_cancel_cb(lv_event_t *e)
{
    gen_pick_close();
}

/**
 * @brief A tap on the dimmed background (not on the dialog) closes it too.
 * @param[in] e  the event
 */
static void gen_backdrop_cb(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == lv_event_get_current_target_obj(e)) {
        gen_pick_close();
    }
}

/* (documented in ui_internal.h) */
void new_puzzle_cb(lv_event_t *e)
{
    lv_obj_t *m = make_msgbox("New puzzle", NULL);
    gen_pick = m;
    gen_query[0] = 0;                               /* (a search lasts while the dialog is open) */
    is_gen_none = false;
    lv_obj_set_width(m, 600);
    make_wrap_text(lv_msgbox_get_content(m), &lv_font_montserrat_16, C_TEXT,
                   "A new puzzle made on the board, with exactly one solution. Easy and Medium need only "
                   "singles; Hard needs pairs or locked candidates; Expert needs more than that.");

    /* the tabs (Grids, Marks, Lines, Clues), then the tab's variants (one checked): rows of four */
    static const char *const CAT_MAP[] = {"Grids", "Marks", "Lines", "Clues", ""};
    for (int c = 0; c < GEN_CATS; c++) {            /* the tab of the variant picked last */
        for (int i = 0; GEN_CAT_VARS[c][i] != GEN_CAT_END; i++) {
            if (GEN_CAT_VARS[c][i] == gen_pick_var) {
                gen_pick_cat = c;
                gen_cat_pick[c] = (uint8_t)gen_pick_var;
            }
        }
    }
    gen_tabs = make_tab_strip(lv_msgbox_get_content(m), CAT_MAP, gen_pick_cat);
    lv_obj_add_event_cb(gen_tabs, gen_cat_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /* the variant buttons, in a box seven rows high that scrolls when a tab (or a search) has more */
    lv_obj_t *box = lv_obj_create(lv_msgbox_get_content(m));
    gen_var_box = box;
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, LV_PCT(100), GEN_ROWS_SHOWN * GEN_ROW_H + (GEN_ROWS_SHOWN - 1) * GEN_ROW_GAP);
    lv_obj_set_style_margin_top(box, 14, 0);
    lv_obj_set_scroll_dir(box, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);   /* (a bar while there's more below) */
    lv_obj_set_style_bg_color(box, C_MUTED, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(box, LV_OPA_60, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(box, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(box, 2, LV_PART_SCROLLBAR);
    lv_obj_add_event_cb(box, gen_scroll_cb, LV_EVENT_SCROLL_BEGIN, NULL);
    lv_obj_t *vm = lv_buttonmatrix_create(box);
    gen_var_bm = vm;
    lv_buttonmatrix_set_one_checked(vm, true);
    lv_obj_set_width(vm, LV_PCT(100));
    lv_obj_set_style_pad_row(vm, GEN_ROW_GAP, 0);
    lv_obj_set_style_pad_all(vm, 0, 0);
    lv_obj_set_style_pad_right(vm, 10, 0);          /* (room for the scroll bar) */
    lv_obj_set_style_pad_column(vm, 8, 0);
    lv_obj_set_style_border_width(vm, 0, 0);
    lv_obj_set_style_bg_opa(vm, LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_font(vm, &lv_font_montserrat_16, 0);   /* (four across: "Consecutive" fits) */
    lv_obj_set_style_bg_color(vm, C_CARD2, LV_PART_ITEMS);
    lv_obj_set_style_text_color(vm, C_TEXT, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(vm, C_ACCENT, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(vm, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_add_event_cb(vm, gen_var_cb, LV_EVENT_VALUE_CHANGED, NULL);
    gen_pick_desc = make_wrap_text(lv_msgbox_get_content(m), &lv_font_montserrat_16, C_MUTED,
                                   GEN_VAR_DESC[gen_pick_var]);
    lv_obj_set_style_margin_top(gen_pick_desc, 8, 0);

    /* the four levels: one row of buttons, a figure growing up from Easy to Expert (the
     * players' avatar emoji, avatars.h) over the level's name */
    static const uint16_t LEVEL_AVATAR[GEN_LEVELS] = {
        225,                                        /* baby: Easy (avatars_order.txt line 226) */
        226,                                        /* child: Medium */
        231,                                        /* man: Hard */
        345,                                        /* prince (the king): Expert */
    };
    lv_obj_t *grid = lv_obj_create(lv_msgbox_get_content(m));
    lv_obj_remove_style_all(grid);
    lv_obj_set_size(grid, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(grid, 10, 0);
    lv_obj_set_style_pad_top(grid, 12, 0);
    for (int lv = 0; lv < GEN_LEVELS; lv++) {
        lv_obj_t *b = make_btn(grid, 0, 0, 0, 72, NULL, NULL, gen_level_cb, (void *)(intptr_t)lv);
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_style_bg_color(b, C_CARD2, 0);
        lv_obj_t *img = lv_image_create(b);
        lv_image_set_src(img, avatar_image(LEVEL_AVATAR[lv]));
        lv_obj_align(img, LV_ALIGN_TOP_MID, 0, 7);
        lv_obj_t *name = lv_label_create(b);
        lv_label_set_text(name, gen_level_name(lv));
        lv_obj_set_style_text_font(name, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(name, C_TEXT, 0);
        lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -6);
        lv_obj_set_style_opa(b, LV_OPA_40, LV_STATE_DISABLED);   /* (Kids 4x4: no Hard, Expert) */
        gen_lvl_btn[lv] = b;
    }
    /* the search (a magnifier) and closing (an X, or a tap beside the dialog) in the title bar, no Cancel row */
    gen_search_btn = lv_msgbox_add_header_button(m, SYMBOL_SEARCH);
    lv_obj_set_size(gen_search_btn, 52, 40);
    lv_obj_set_style_bg_color(gen_search_btn, C_CARD2, 0);
    lv_obj_set_style_bg_color(gen_search_btn, C_ACCENT, LV_STATE_CHECKED);
    lv_obj_set_style_text_font(gen_search_btn, &font_icons_24, 0);
    lv_obj_set_style_text_color(gen_search_btn, C_TEXT, 0);
    lv_obj_set_style_text_color(gen_search_btn, lv_color_white(), LV_STATE_CHECKED);   /* (lit: a search on) */
    lv_obj_set_style_radius(gen_search_btn, 8, 0);
    lv_obj_set_style_shadow_width(gen_search_btn, 0, 0);
    lv_obj_add_event_cb(gen_search_btn, gen_search_cb, LV_EVENT_CLICKED, NULL);
    gen_cat_show(gen_pick_cat);                     /* (the tab's variants, its description, the levels) */

    lv_obj_t *x = lv_msgbox_add_header_button(m, LV_SYMBOL_CLOSE);
    lv_obj_set_size(x, 52, 40);
    lv_obj_set_style_bg_color(x, C_CARD2, 0);
    lv_obj_set_style_text_color(x, C_TEXT, 0);
    lv_obj_set_style_radius(x, 8, 0);
    lv_obj_set_style_shadow_width(x, 0, 0);
    lv_obj_add_event_cb(x, gen_cancel_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *head = lv_msgbox_get_header(m);
    lv_obj_set_height(head, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_ver(head, 6, 0);
    lv_obj_t *backdrop = lv_obj_get_parent(m);         /* the modal's dimmed layer */
    if (backdrop && backdrop != lv_layer_top()) {
        lv_obj_add_event_cb(backdrop, gen_backdrop_cb, LV_EVENT_CLICKED, NULL);
    }
}
