/*
 * PC-side tests: the parts of the firmware that are plain C (no LVGL, no ESP-IDF),
 * built with the host's compiler (tests/Makefile, `make -C tests`):
 *
 *   src/gen_*.c       geometry, solver, grader, generator, hints, layout texts
 *   src/puzzles_data.c the 1600 built-in puzzles
 *   src/sdx.c         the puzzle line format (.sdx import / export, Send by sound)
 *   src/<name>_core.c the screens' plain-C halves: the rules check, hints' words, sharing, the daily puzzle
 *
 * Each test prints one line; any failed check prints where and the run ends with a
 * non-zero status. The "golden" values pin what a seed produces, so a change to the
 * generator that would change the daily puzzles (made from the date) shows up here.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "generator.h"
#include "gen_bits.h"
#include "gen_internal.h"               /* (is_gen_b9_line_ok(): Before Nine's line check) */
#include "canon_core.h"
#include "search_core.h"
#include "plays_search_core.h"
#include "avatar_search_core.h"
#include "avatar_tones.h"
#include "store.h"
#include "learn_core.h"
#include "puzzles.h"
#include "sdx.h"
#include "game_core.h"
#include "hint_core.h"
#include "share_core.h"
#include "daily_core.h"
#include "import_parse.h"
#include "saver_rain_core.h"
#include "saver_attractor_core.h"
#include "saver_boids_core.h"
#include "saver_lissajous_core.h"
#include "saver_pendulum_core.h"
#include "saver_automata_core.h"
#include "saver_automata3d_core.h"
#include "saver_stars_core.h"
#include "saver_mandel_core.h"
#include "saver_fluid_core.h"
#include "saver_ripple_core.h"
#include "saver_ising_core.h"
#include "saver_cloth_core.h"
#include "saver_maze3d_core.h"
#include "saver_snake_core.h"
#include "saver_hourglass_core.h"
#include "saver_galton_core.h"
#include "saver_viz_core.h"
#include "saver_galaxy_core.h"
#include "four_core.h"
#include "reversi_core.h"
#include "mines_core.h"
#include "pairs_core.h"
#include "nono_core.h"
#include "dots_core.h"
#include "slide_core.h"
#include "lights_core.h"
#include "five_core.h"
#include "mancala_core.h"
#include "checkers_core.h"
#include "sea_core.h"
#include "morris_core.h"
#include "peg_core.h"
#include "spectrum_core.h"

static int s_checks, s_failed;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        s_checks++;                                                                   \
        if (!(cond)) {                                                                \
            s_failed++;                                                               \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
        }                                                                             \
    } while (0)
#define CHECKF(cond, ...)                                                             \
    do {                                                                              \
        s_checks++;                                                                   \
        if (!(cond)) {                                                                \
            s_failed++;                                                               \
            printf("    FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);                \
            printf(__VA_ARGS__);                                                      \
            printf("\n");                                                             \
        }                                                                             \
    } while (0)

/* ---------------------------------------------------------------- helpers */

static uint32_t fnv1a(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n--) {
        h = (h ^ *p++) * 16777619u;
    }
    return h;
}

/* every active unit of the board holds 1..n once each, and the givens are kept */
static bool is_solved_ok(const sudoku_geom_t *g, const uint8_t givens[81], const uint8_t sol[81])
{
    for (int i = 0; i < g->nunits; i++) {
        int u = g->unit_ids[i];
        unsigned seen = 0;
        for (int k = 0; k < g->n; k++) {
            int c = g->unit[u][k], d = sol[c];
            if (d < 1 || d > g->n || (seen >> d & 1)) {
                return false;
            }
            seen |= 1u << d;
        }
    }
    for (int c = 0; c < 81; c++) {
        if (givens[c] && givens[c] != sol[c]) {
            return false;
        }
        if (!g->used[c] && sol[c]) {
            return false;
        }
    }
    for (int k = 0; k < g->ncells; k++) {           /* peers differ (Anti-Knight, Anti-King too) */
        int c = g->cells[k];
        for (int p = 0; p < g->npeers[c]; p++) {
            if (sol[g->peers[c][p]] == sol[c]) {
                return false;
            }
        }
    }
    for (int k = 0; g->variant == VAR_ARGYLE && k < ARGYLE_LINES; k++) {   /* Argyle: no repeat on a line */
        uint8_t line[9];
        unsigned seen = 0;
        for (int i = 0, n = sudoku_argyle_line(k, line); i < n; i++) {
            if (seen >> sol[line[i]] & 1) {
                return false;
            }
            seen |= 1u << sol[line[i]];
        }
    }
    for (int c = 0; g->variant == VAR_MINMAX && c < 81; c++) {   /* Local Min/Max: a mark beats (or loses to) every neighbour */
        const int nb[4] = {c % 9 ? c - 1 : -1, c % 9 < 8 ? c + 1 : -1, c > 8 ? c - 9 : -1, c < 72 ? c + 9 : -1};
        for (int j = 0; g->parity[c] && j < 4; j++) {
            if (nb[j] >= 0 && (g->parity[c] == PARITY_MAX ? sol[c] <= sol[nb[j]] : sol[c] >= sol[nb[j]])) {
                return false;
            }
        }
    }
    for (int c = 0; g->variant == VAR_FORTRESS && c < 81; c++) {   /* Fortress: grey beats a white neighbour */
        for (int k = 0; k < 2; k++) {
            int o = k ? c + 9 : c + 1;
            if ((!k && c % 9 == 8) || o > 80 || !g->parity[c] == !g->parity[o]) {
                continue;
            }
            if ((g->parity[c] ? sol[c] < sol[o] : sol[c] > sol[o])) {
                return false;
            }
        }
    }
    for (int c = 0; g->consec_on && c < 81; c++) {  /* Consecutive, Non-Consecutive: bar = 1 apart */
        if (c % 9 < 8 && (abs(sol[c] - sol[c + 1]) == 1) != ((g->consec[c] & CONSEC_RIGHT) != 0)) {
            return false;
        }
        if (c < 72 && (abs(sol[c] - sol[c + 9]) == 1) != ((g->consec[c] & CONSEC_DOWN) != 0)) {
            return false;
        }
    }
    for (int c = 0; g->edge_kind && c < 81; c++) {  /* Kropki, XV, Greater-Than: the marks (and none) */
        if (c % 9 < 8 && !is_sudoku_edge_ok(g->edge_kind, EDGE_RIGHT(g->edge[c]), sol[c], sol[c + 1])) {
            return false;
        }
        if (c < 72 && !is_sudoku_edge_ok(g->edge_kind, EDGE_DOWN(g->edge[c]), sol[c], sol[c + 9])) {
            return false;
        }
    }
    for (int t = 0; t < g->nthermos; t++) {         /* the lines: Thermo, Arrow, Renban, Whispers, Palindrome, Region Sum */
        int n = g->thermo_n[t], lo = 10, hi = 0, sum = 0;
        unsigned seen = 0;
        for (int i = 0; i < n; i++) {
            int x = sol[g->thermo_cell[t][i]];
            if (i && g->line_kind == LINE_THERMO && x <= sol[g->thermo_cell[t][i - 1]]) {
                return false;
            }
            if (i && g->line_kind == LINE_WHISPER && abs(x - sol[g->thermo_cell[t][i - 1]]) < 5) {
                return false;
            }
            if (i && g->line_kind == LINE_DUTCH && abs(x - sol[g->thermo_cell[t][i - 1]]) < 4) {
                return false;
            }
            if (i && g->line_kind == LINE_PARITY && !((x ^ sol[g->thermo_cell[t][i - 1]]) & 1)) {
                return false;
            }
            if (i && g->line_kind == LINE_KLINE && !is_sudoku_kline_pair(x, sol[g->thermo_cell[t][i - 1]])) {
                return false;
            }
            if (i && g->line_kind == LINE_SLOW && x < sol[g->thermo_cell[t][i - 1]]) {
                return false;
            }
            for (int j = 0; g->line_kind == LINE_NABNER && j < i; j++) {   /* Nabner: every two 2 or more apart */
                if (abs(x - sol[g->thermo_cell[t][j]]) < 2) {
                    return false;
                }
            }
            if (g->line_kind == LINE_RENBAN && (seen >> x & 1)) {
                return false;
            }
            seen |= 1u << x;
            if (x < lo) {
                lo = x;
            }
            if (x > hi) {
                hi = x;
            }
            if (i) {
                sum += x;
            }
        }
        if (g->line_kind == LINE_RENBAN && hi - lo != n - 1) {
            return false;
        }
        for (int i = 2; g->line_kind == LINE_SAMEDIFF && i < n; i++) {   /* Same Difference: one distance, not 0 */
            if (abs(sol[g->thermo_cell[t][i]] - sol[g->thermo_cell[t][i - 1]]) !=
                    abs(sol[g->thermo_cell[t][1]] - sol[g->thermo_cell[t][0]])) {
                return false;
            }
        }
        if (g->line_kind == LINE_SAMEDIFF && sol[g->thermo_cell[t][1]] == sol[g->thermo_cell[t][0]]) {
            return false;
        }
        for (int i = 2; g->line_kind == LINE_SEQ && i < n; i++) {   /* Sequence: one step all along, not 0 */
            if (sol[g->thermo_cell[t][i]] - sol[g->thermo_cell[t][i - 1]] !=
                    sol[g->thermo_cell[t][1]] - sol[g->thermo_cell[t][0]] ||
                    sol[g->thermo_cell[t][1]] == sol[g->thermo_cell[t][0]]) {
                return false;
            }
        }
        if (g->line_kind == LINE_ARROW && sum != sol[g->thermo_cell[t][0]]) {
            return false;
        }
        for (int i = 0; g->line_kind == LINE_PALINDROME && i < n / 2; i++) {
            if (sol[g->thermo_cell[t][i]] != sol[g->thermo_cell[t][n - 1 - i]]) {
                return false;
            }
        }
        for (int i = 0; g->line_kind == LINE_WPAL && i < n / 2; i++) {
            if ((sol[g->thermo_cell[t][i]] ^ sol[g->thermo_cell[t][n - 1 - i]]) & 1) {
                return false;
            }
        }
        for (int i = 0; g->line_kind == LINE_ZIPPER && i < n / 2; i++) {   /* one total: the middle (odd) or the middle pair's */
            int tot = n % 2 ? sol[g->thermo_cell[t][n / 2]] : sol[g->thermo_cell[t][n / 2 - 1]] + sol[g->thermo_cell[t][n / 2]];
            if (sol[g->thermo_cell[t][i]] + sol[g->thermo_cell[t][n - 1 - i]] != tot) {
                return false;
            }
        }
        for (int i = 0; (g->line_kind == LINE_ENTROPIC || g->line_kind == LINE_MODULAR) && i + 2 < n; i++) {
            int seen = 0;                           /* any three in a row: three groups */
            for (int j = i; j < i + 3; j++) {
                seen |= 1 << sudoku_line_group(g->line_kind, sol[g->thermo_cell[t][j]]);
            }
            if (seen != 7) {
                return false;
            }
        }
        if (g->line_kind == LINE_BETWEEN) {         /* strictly between the end circles */
            int a = sol[g->thermo_cell[t][0]], b = sol[g->thermo_cell[t][n - 1]], lo2 = a < b ? a : b, hi2 = a < b ? b : a;
            for (int i = 1; i < n - 1; i++) {
                int x = sol[g->thermo_cell[t][i]];
                if (x <= lo2 || x >= hi2) {
                    return false;
                }
            }
        }
        if (g->line_kind == LINE_AVG) {             /* the circle is the others' average */
            int sum = 0;
            for (int i = 1; i < n; i++) {
                sum += sol[g->thermo_cell[t][i]];
            }
            if (sum != sol[g->thermo_cell[t][0]] * (n - 1)) {
                return false;
            }
        }
        if (g->line_kind == LINE_PILL) {            /* the pill's number is the shaft's sum */
            int sum = 0;
            for (int i = 2; i < n; i++) {
                sum += sol[g->thermo_cell[t][i]];
            }
            if (sum != 10 * sol[g->thermo_cell[t][0]] + sol[g->thermo_cell[t][1]]) {
                return false;
            }
        }
        if (g->line_kind == LINE_TEN) {             /* runs of 10, end to end */
            int run = 0;
            for (int i = 0; i < n; i++) {
                run += sol[g->thermo_cell[t][i]];
                run = run == 10 ? 0 : run;
                if (run > 10) {
                    return false;
                }
            }
            if (run) {
                return false;
            }
        }
        if (g->line_kind == LINE_LOCKOUT || g->line_kind == LINE_DARROW) {   /* the two ends' rule */
            int a = sol[g->thermo_cell[t][0]], b = sol[g->thermo_cell[t][n - 1]], lo2 = a < b ? a : b, hi2 = a < b ? b : a;
            int sum = 0;
            for (int i = 1; i < n - 1; i++) {
                int x = sol[g->thermo_cell[t][i]];
                sum += x;
                if (g->line_kind == LINE_LOCKOUT && x >= lo2 && x <= hi2) {
                    return false;
                }
            }
            if (g->line_kind == LINE_LOCKOUT ? hi2 - lo2 < 4 : sum != a + b) {
                return false;
            }
        }
        if (g->line_kind == LINE_REGIONSUM) {
            int part[9], np;
            bool full[9];
            np = sudoku_regionsum_parts(g, t, sol, part, full);
            for (int j = 1; j < np; j++) {
                if (part[j] != part[0]) {
                    return false;
                }
            }
            if (np < 2) {
                return false;
            }
        }
    }
    for (int lu = 0; (g->outside || g->rossini) && lu < 18; lu++) {   /* Outside, Rossini: the first three */
        int x[3];
        for (int k = 0; k < 3; k++) {
            x[k] = sol[lu < 9 ? lu * 9 + k : k * 9 + lu - 9];
        }
        if (g->outside && (g->outside_set[lu] & ~((1u << x[0]) | (1u << x[1]) | (1u << x[2])))) {
            return false;
        }
        bool up = x[0] < x[1] && x[1] < x[2], down = x[0] > x[1] && x[1] > x[2];
        if (g->rossini && (g->rossini_dir[lu] == ROSSINI_UP ? !up : g->rossini_dir[lu] == ROSSINI_DOWN ? !down : up || down)) {
            return false;
        }
    }
    for (int k = 0; g->magic && k < 3; k++) {       /* Magic Square: the centre box's lines */
        const int r = (3 + k) * 9 + 3, c = 3 * 9 + 3 + k;
        if (sol[r] + sol[r + 1] + sol[r + 2] != 15 || sol[c] + sol[c + 9] + sol[c + 18] != 15) {
            return false;
        }
    }
    if (g->magic && (sol[30] + sol[40] + sol[50] != 15 || sol[32] + sol[40] + sol[48] != 15)) {
        return false;
    }
    for (int dg = 0; g->antidiag && dg < 2; dg++) {   /* Anti-Diagonal: three different digits at most */
        uint16_t have = 0;
        for (int k = 0; k < 9; k++) {
            have |= (uint16_t)(1u << sol[dg ? k * 9 + 8 - k : k * 10]);
        }
        if (__builtin_popcount(have) > 3) {
            return false;
        }
    }
    for (int c = 0; g->flatmates && c < 81; c++) {   /* Dutch Flatmates: every 5 with a 1 above or a 9 below */
        if (sol[c] == 5 && !((c > 8 && sol[c - 9] == 1) || (c < 72 && sol[c + 9] == 9))) {
            return false;
        }
    }
    if (g->circles) {                               /* Count Circles: each digit in circles in exactly that many */
        int cnt[10] = {0};
        for (int k = 0; k < g->ncirc; k++) {
            cnt[sol[g->circ_cell[k]]]++;
        }
        for (int d = 1; d <= 9; d++) {
            if (cnt[d] && cnt[d] != d) {
                return false;
            }
        }
    }
    for (int tl = 0; g->batten && tl < 72; tl++) {  /* Battenburg: a mark exactly where odd and even are checkered */
        if (tl % 9 == 8) {
            continue;
        }
        const int a = sol[tl], b = sol[tl + 1], c = sol[tl + 9], d = sol[tl + 10];
        const bool checker = (a % 2 == d % 2) && (b % 2 == c % 2) && (a % 2 != b % 2);
        if (checker != (g->bat[tl] != 0)) {
            return false;
        }
    }
    for (int tl = 0; g->clockface && tl < 72; tl++) {
        /* Clockface: a circle's digits go round its way (worked out
                                                         * here: one step down clockwise for white, one up for black) */
        if (tl % 9 == 8 || !g->clk[tl]) {
            continue;
        }
        const int q[4] = {sol[tl], sol[tl + 1], sol[tl + 10], sol[tl + 9]};
        int down = 0, up = 0;
        for (int k = 0; k < 4; k++) {
            down += q[(k + 1) % 4] < q[k];
            up += q[(k + 1) % 4] > q[k];
            for (int j = k + 1; j < 4; j++) {
                if (q[j] == q[k]) {
                    return false;
                }
            }
        }
        if ((g->clk[tl] == CLOCK_CW ? down : up) != 1) {
            return false;
        }
    }
    for (int lu = 0; g->bf && lu < 18; lu++) {      /* Battlefield: the overlap's or the gap's sum (worked out here) */
        int x[9], sum = 0;
        for (int k = 0; k < 9; k++) {
            x[k] = sol[lu < 9 ? lu * 9 + k : k * 9 + lu - 9];
        }
        const int X = x[0], Y = x[8];
        for (int k = 0; k < 9; k++) {
            const bool in_x = k < X, in_y = k >= 9 - Y;
            sum += X + Y > 9 ? (in_x && in_y ? x[k] : 0) : (!in_x && !in_y ? x[k] : 0);
        }
        if (g->bf_clue[lu] && sum != g->bf_clue[lu] - 1) {
            return false;
        }
    }
    for (int lu = 0; g->n9 && lu < 18; lu++) {      /* Next to Nine: the digits beside the 9 (worked out here) */
        int k = 0, set = 0;
        while (k < 9 && sol[lu < 9 ? lu * 9 + k : k * 9 + lu - 9] != 9) {
            k++;
        }
        for (int j = k - 1; j <= k + 1; j += 2) {
            if (j >= 0 && j < 9) {
                set |= 1 << (sol[lu < 9 ? lu * 9 + j : j * 9 + lu - 9] - 1);
            }
        }
        if (g->n9_set[lu] && set != g->n9_set[lu]) {
            return false;
        }
    }
    for (int c = 0; g->s9 && c < 81; c++) {         /* Search Nine: an arrow's digit is how far its 9 is (walked here) */
        const int dr = g->s9_dir[c] == 3 ? 1 : g->s9_dir[c] == 1 ? -1 : 0;
        const int dc = g->s9_dir[c] == 2 ? 1 : g->s9_dir[c] == 4 ? -1 : 0;
        if (!dr && !dc) {
            continue;
        }
        int r = c / 9, q = c % 9, k = 0;
        do {
            r += dr;
            q += dc;
            k++;
        } while (r >= 0 && r < 9 && q >= 0 && q < 9 && sol[r * 9 + q] != 9);
        if (r < 0 || r > 8 || q < 0 || q > 8 || sol[c] != k) {
            return false;
        }
    }
    for (int q = 0; q < g->nclone; q++) {           /* Clone Sudoku: each cell the same as its clone, moved */
        for (int k = 0; k < g->clone_n[q]; k++) {
            const int a = g->clone_cell[q][k], b = (a / 9 + g->clone_dr[q]) * 9 + a % 9 + g->clone_dc[q];
            if (sol[a] != sol[b]) {
                return false;
            }
        }
    }
    for (int tl = 0; g->quadro && tl < 72; tl++) {   /* Quadro: every 2x2 block mixed */
        if (tl % 9 == 8) {
            continue;                               /* (no block starts in the last column) */
        }
        const int p = sol[tl] % 2 + sol[tl + 1] % 2 + sol[tl + 9] % 2 + sol[tl + 10] % 2;
        if (p == 0 || p == 4) {
            return false;
        }
    }
    for (int a = 0; g->aq9 && a < 81; a++) {        /* Anti-Queen 9s: no 9s on one diagonal */
        for (int b = a + 1; sol[a] == 9 && b < 81; b++) {
            if (sol[b] == 9 && abs(a / 9 - b / 9) == abs(a % 9 - b % 9)) {
                return false;
            }
        }
    }
    for (int c = 0; g->psym && c < 81; c++) {       /* Point Symmetry: mirrored cells make 10 */
        if (sol[c] + sol[80 - c] != 10) {
            return false;
        }
    }
    for (int lu = 0; g->b9 && lu < 18; lu++) {      /* Before Nine: the digits before the 9 (worked out here) */
        int sum = 0;
        for (int k = 0; k < 9; k++) {
            const int x = sol[lu < 9 ? lu * 9 + k : k * 9 + lu - 9];
            if (x == 9) {
                break;
            }
            sum += x;
        }
        if (g->b9_sum[lu] && sum != g->b9_sum[lu]) {
            return false;
        }
    }
    for (int q = 0; q < g->nmx; q++) {              /* Mathrax: both diagonal pairs make the clue (worked out here) */
        const int at = g->mx_at[q], op = g->mx_op[q], n = g->mx_val[q];
        const int pair[2][2] = {{sol[at], sol[at + 10]}, {sol[at + 1], sol[at + 9]}};
        for (int k = 0; k < 2; k++) {
            const int a = pair[k][0], b = pair[k][1], hi = a > b ? a : b, lo = a + b - hi;
            const bool ok = op == MX_SUM ? a + b == n : op == MX_DIFF ? hi - lo == n : op == MX_PROD ? a * b == n
                            : op == MX_QUOT ? hi == lo * n : op == MX_EVEN ? a % 2 == 0 && b % 2 == 0
                            : op == MX_ODD ? a % 2 && b % 2 : false;
            if (!ok) {
                return false;
            }
        }
    }
    for (int lu = 0; g->psky && lu < 18; lu++) {    /* Odd/Even Skyscrapers: the clues */
        const int c = g->psky_clue[lu];
        if (c && sudoku_psky_of(sol, lu, (c & PSKY_EVEN) != 0) != (c & ~PSKY_EVEN)) {
            return false;
        }
    }
    for (int r = 0; g->idx159 && r < 9; r++) {     /* 159 Sudoku: column k says where the k is */
        for (int k = 1; k <= 9; k += 4) {
            if (sol[r * 9 + sol[r * 9 + k - 1] - 1] != k) {
                return false;
            }
        }
    }
    for (int c = 0; g->diag_nc && c < 81; c++) {    /* Diagonal (Non-)Consecutive: corners 1 apart just where marked */
        if (c % 9 < 8 && c < 72 && (abs(sol[c] - sol[c + 10]) == 1) != ((g->dmark[c] & DMARK_DR) != 0)) {
            return false;
        }
        if (c % 9 > 0 && c < 72 && (abs(sol[c] - sol[c + 8]) == 1) != ((g->dmark[c] & DMARK_DL) != 0)) {
            return false;
        }
    }
    for (int lu = 0; g->frame && lu < 18; lu++) {   /* Frame: the first three digits' sums */
        int cells[9];
        for (int k = 0; k < 9; k++) {
            cells[k] = lu < 9 ? lu * 9 + k : k * 9 + lu - 9;
        }
        if (g->frame_sum[lu] && sol[cells[0]] + sol[cells[1]] + sol[cells[2]] != g->frame_sum[lu]) {
            return false;
        }
    }
    for (int lu = 0; g->xsums && lu < 18; lu++) {   /* X-Sums: the first X digits' sums */
        if (g->xsum[lu] && sudoku_xsum_of(sol, lu) != g->xsum[lu]) {
            return false;
        }
    }
    for (int lu = 0; g->nrooms && lu < 18; lu++) {   /* Numbered Rooms: the X-th cell's digit */
        int cells[9];
        for (int k = 0; k < 9; k++) {
            cells[k] = lu < 9 ? lu * 9 + k : k * 9 + lu - 9;
        }
        if (g->nroom[lu] && sol[cells[sol[cells[0]] - 1]] != g->nroom[lu]) {
            return false;
        }
    }
    for (int lu = 0; g->skysum && lu < 18; lu++) {   /* Sum Skyscrapers: the buildings seen, added up */
        int sum = 0, top = 0;
        for (int k = 0; g->sky_sum[lu] && k < 9; k++) {
            int x = sol[lu < 9 ? lu * 9 + k : k * 9 + lu - 9];
            if (x > top) {
                top = x;
                sum += x;
            }
        }
        if (g->sky_sum[lu] && sum != g->sky_sum[lu]) {
            return false;
        }
    }
    for (int lu = 0; g->skyscraper && lu < 18; lu++) {   /* Skyscraper: the buildings seen */
        int seen = 0, top = 0;
        for (int k = 0; g->sky[lu] && k < 9; k++) {
            int x = sol[lu < 9 ? lu * 9 + k : k * 9 + lu - 9];
            if (x > top) {
                top = x;
                seen++;
            }
        }
        if (g->sky[lu] && seen != g->sky[lu]) {
            return false;
        }
    }
    for (int k = 0; k < g->nlk; k++) {              /* Little Killer: the diagonals' sums */
        int sum = 0;
        for (int j = 0; j < g->lk_n[k]; j++) {
            sum += sol[g->lk_cell[k][j]];
        }
        if (sum != g->lk_sum[k]) {
            return false;
        }
    }
    for (int q = 0; q < g->nquads; q++) {           /* Quadruple: every circle's digits are there */
        int empty;
        if (sudoku_quad_missing(g, q, sol, &empty) != 0) {
            return false;
        }
    }
    uint8_t dbl[81] = {0};                          /* Doublers: its doublers, checked one per row, column, box */
    if (g->doublers) {
        unsigned rows = 0, cols = 0, boxes = 0, digits = 0;
        if (!sudoku_doublers(g, sol, dbl)) {
            return false;
        }
        for (int c = 0; c < 81; c++) {
            if (dbl[c]) {
                if ((rows >> (c / 9) & 1) || (cols >> (c % 9) & 1) || (boxes >> g->region[c] & 1) || (digits >> sol[c] & 1)) {
                    return false;
                }
                rows |= 1u << (c / 9);
                cols |= 1u << (c % 9);
                boxes |= 1u << g->region[c];
                digits |= 1u << sol[c];
            }
        }
        if (rows != 0x1FF || cols != 0x1FF || boxes != 0x1FF) {
            return false;
        }
    }
    for (int k = 0; k < g->ncages; k++) {           /* Killer: the cage sums (Doublers: its doublers twice) */
        int sum = 0;
        for (int j = 0; j < g->cage_n[k]; j++) {
            sum += sol[g->cage_cell[k][j]] * (1 + dbl[g->cage_cell[k][j]]);
        }
        if (g->cage_sum[k] && sum != g->cage_sum[k]) {   /* (Sumless Killer: none) */
            return false;
        }
        int prod = 1;
        for (int j = 0; j < g->cage_n[k]; j++) {
            prod *= sol[g->cage_cell[k][j]];
        }
        if (g->cage_prod[k] && prod != g->cage_prod[k]) {   /* Product Killer */
            return false;
        }
        if (g->cage_dq[k] && (g->cage_n[k] != 2 ||   /* Calcudoku Killer's - and / */
                              !is_calc_pair(g->cage_op[k], g->cage_dq[k], sol[g->cage_cell[k][0]], sol[g->cage_cell[k][1]]))) {
            return false;
        }
        for (int i = 0; i < g->cage_n[k]; i++) {   /* and no repeat in a cage */
            for (int j = 0; j < i; j++) {
                if (sol[g->cage_cell[k][i]] == sol[g->cage_cell[k][j]]) {
                    return false;
                }
            }
        }
    }
    return true;
}

/* givens only on the board's cells, digits 1..n */
static bool is_givens_ok(const sudoku_geom_t *g, const uint8_t givens[81])
{
    for (int c = 0; c < 81; c++) {
        if (givens[c] > g->n) {
            return false;
        }
        if (givens[c] && !g->used[c]) {
            return false;
        }
    }
    return true;
}

/* the parts of two boards a puzzle's layout decides */
static bool is_same_layout(const sudoku_geom_t *a, const sudoku_geom_t *b)
{
    return a->variant == b->variant && a->n == b->n && !memcmp(a->region, b->region, 81) &&
           a->ncages == b->ncages && !memcmp(a->cage_of, b->cage_of, 81) &&
           !memcmp(a->cage_sum, b->cage_sum, sizeof(a->cage_sum)) && !memcmp(a->parity, b->parity, 81) &&
           !memcmp(a->consec, b->consec, 81) && a->nthermos == b->nthermos &&
           !memcmp(a->thermo_of, b->thermo_of, 81) && !memcmp(a->thermo_pos, b->thermo_pos, 81) &&
           a->skyscraper == b->skyscraper && !memcmp(a->sky, b->sky, 18) && a->nlk == b->nlk &&
           a->xsums == b->xsums && !memcmp(a->xsum, b->xsum, 18) && a->frame == b->frame &&
           !memcmp(a->frame_sum, b->frame_sum, 18) && a->outside == b->outside &&
           !memcmp(a->outside_set, b->outside_set, sizeof(a->outside_set)) && a->rossini == b->rossini &&
           !memcmp(a->rossini_dir, b->rossini_dir, 18) && a->diag_nc == b->diag_nc && !memcmp(a->dmark, b->dmark, 81) &&
           a->idx159 == b->idx159 && a->antidiag == b->antidiag && a->magic == b->magic && a->psky == b->psky &&
           !memcmp(a->psky_clue, b->psky_clue, 18) && !memcmp(a->cage_prod, b->cage_prod, sizeof(a->cage_prod)) &&
           !memcmp(a->lk_sum, b->lk_sum, a->nlk) && !memcmp(a->lk_dir, b->lk_dir, a->nlk) &&
           !memcmp(a->lk_cell, b->lk_cell, sizeof(a->lk_cell[0]) * a->nlk) &&
           a->line_kind == b->line_kind && a->sandwich == b->sandwich && !memcmp(a->sandwich_sum, b->sandwich_sum, 18) &&
           a->edge_kind == b->edge_kind && !memcmp(a->edge, b->edge, sizeof(a->edge)) && a->nquads == b->nquads &&
           !memcmp(a->quad_at, b->quad_at, a->nquads) && !memcmp(a->quad_n, b->quad_n, a->nquads) &&
           !memcmp(a->quad_dig, b->quad_dig, sizeof(a->quad_dig[0]) * a->nquads) && a->nrooms == b->nrooms &&
           !memcmp(a->nroom, b->nroom, 18) && a->skysum == b->skysum && !memcmp(a->sky_sum, b->sky_sum, 18) &&
           a->n9 == b->n9 && !memcmp(a->n9_set, b->n9_set, 18) && a->nclone == b->nclone &&
           a->s9 == b->s9 && !memcmp(a->s9_dir, b->s9_dir, 81) && a->bf == b->bf && !memcmp(a->bf_clue, b->bf_clue, 18) &&
           a->batten == b->batten && !memcmp(a->bat, b->bat, 81) && a->clockface == b->clockface &&
           !memcmp(a->clk, b->clk, 81) && a->percent == b->percent &&
           !memcmp(a->clone_of, b->clone_of, 81) && a->quadro == b->quadro && a->aq9 == b->aq9 && a->psym == b->psym && a->b9 == b->b9 && !memcmp(a->b9_sum, b->b9_sum, 18) &&
           a->flatmates == b->flatmates && a->nmx == b->nmx && !memcmp(a->mx_at, b->mx_at, a->nmx) &&
           !memcmp(a->mx_op, b->mx_op, a->nmx) && !memcmp(a->mx_val, b->mx_val, a->nmx) &&
           !memcmp(a->mx_of, b->mx_of, sizeof(a->mx_of));
}

/* the layout texts of a board, as the game keeps them (sudoku_db's generated table) */
static void layout_texts(const sudoku_geom_t *g, char regions[82], char *cages, char *marks, char *thermos, int len)
{
    regions[0] = cages[0] = marks[0] = thermos[0] = 0;
    switch (g->variant) {
    case VAR_JIGSAW:
    case VAR_JIG5:
    case VAR_JIG6:
    case VAR_JIG7:
    case VAR_JIG8:
    case VAR_TORUS:
    case VAR_JIGX:
        for (int i = 0; i < 81; i++) {
            regions[i] = (char)('0' + g->region[i]);
        }
        regions[81] = 0;
        break;
    case VAR_KILLER:
    case VAR_SUMLESS:
    case VAR_PRODUCT:
    case VAR_CALC:
    case VAR_DOUBLER:
    case VAR_REGIONS:
        sudoku_cages_text(g, cages, len);
        break;
    case VAR_QUAD:
        sudoku_quads_text(g, cages, len);
        break;
    case VAR_DIFF:
    case VAR_PRODDOT:
    case VAR_RATIO:
        sudoku_diff_text(g, cages, len);
        break;
    case VAR_MATHRAX:
        sudoku_mathrax_text(g, cages, len);
        break;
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
        sudoku_marks_text(g, marks, len);
        break;
    case VAR_SANDWICH:
        sudoku_sandwich_text(g, marks, len);
        break;
    case VAR_SKY:
        sudoku_sky_text(g, marks, len);
        break;
    case VAR_XSUM:
        sudoku_xsum_text(g, marks, len);
        break;
    case VAR_NROOMS:
        sudoku_nroom_text(g, marks, len);
        break;
    case VAR_SKYSUM:
        sudoku_skysum_text(g, marks, len);
        break;
    case VAR_B9:
        sudoku_b9_text(g, marks, len);
        break;
    case VAR_N9:
        sudoku_n9_text(g, marks, len);
        break;
    case VAR_S9:
        sudoku_s9_text(g, marks, len);
        break;
    case VAR_BF:
        sudoku_bf_text(g, marks, len);
        break;
    case VAR_BATTEN:
        sudoku_batten_text(g, marks, len);
        break;
    case VAR_CLOCK:
        sudoku_clock_text(g, marks, len);
        break;
    case VAR_CLONE:
        sudoku_clone_text(g, cages, len);
        break;
    case VAR_PSKY:
        sudoku_psky_text(g, marks, len);
        break;
    case VAR_FRAME:
        sudoku_frame_text(g, marks, len);
        break;
    case VAR_OUTSIDE:
        sudoku_outside_text(g, marks, len);
        break;
    case VAR_ROSSINI:
        sudoku_rossini_text(g, marks, len);
        break;
    case VAR_LK:
        sudoku_lk_text(g, cages, len);
        break;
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
        sudoku_thermos_text(g, thermos, len);
        break;
    default:
        break;
    }
}

/* ---------------------------------------------------------------- tests */

/* a row's or column's clue (Sandwich's sum, an outside clue), by variant */
static unsigned clue_get(const sudoku_geom_t *g, int lu)
{
    switch (g->variant) {
    case VAR_SANDWICH:
        return g->sandwich_sum[lu];
    case VAR_SKY:
        return g->sky[lu];
    case VAR_XSUM:
        return g->xsum[lu];
    case VAR_FRAME:
        return g->frame_sum[lu];
    case VAR_OUTSIDE:
        return g->outside_set[lu];
    case VAR_ROSSINI:
        return g->rossini_dir[lu];
    case VAR_NROOMS:
        return g->nroom[lu];
    case VAR_SKYSUM:
        return g->sky_sum[lu];
    case VAR_PSKY:
        return g->psky_clue[lu];
    case VAR_N9:
        return g->n9_set[lu];
    case VAR_BF:
        return g->bf_clue[lu];
    default:
        return g->b9_sum[lu];
    }
}

/* the same, set */
static void clue_set(sudoku_geom_t *g, int lu, unsigned c)
{
    switch (g->variant) {
    case VAR_SANDWICH:
        g->sandwich_sum[lu] = (uint8_t)c;
        break;
    case VAR_SKY:
        g->sky[lu] = (uint8_t)c;
        break;
    case VAR_XSUM:
        g->xsum[lu] = (uint8_t)c;
        break;
    case VAR_FRAME:
        g->frame_sum[lu] = (uint8_t)c;
        break;
    case VAR_OUTSIDE:
        g->outside_set[lu] = (uint16_t)c;
        break;
    case VAR_ROSSINI:
        g->rossini_dir[lu] = (uint8_t)c;
        break;
    case VAR_NROOMS:
        g->nroom[lu] = (uint8_t)c;
        break;
    case VAR_SKYSUM:
        g->sky_sum[lu] = (uint8_t)c;
        break;
    case VAR_PSKY:
        g->psky_clue[lu] = (uint8_t)c;
        break;
    case VAR_BF:
        g->bf_clue[lu] = (uint8_t)c;
        break;
    case VAR_N9:
        g->n9_set[lu] = (uint8_t)c;
        break;
    default:
        g->b9_sum[lu] = (uint8_t)c;
        break;
    }
}

/* a board of marks, circles or outside clues turned by t (canon_cell(): a cell c to canon_cell(t, 9, c), as the
 * givens are turned below), written as its layout texts and read back as an import would (sdx_geom()) */
static bool turn_layout(const sudoku_geom_t *b, int t, sudoku_geom_t *out)
{
    static sudoku_geom_t tg;
    static char cages[STATS_CAGES_LEN_T], thermos[STATS_CAGES_LEN_T];
    char marks[82];
    tg = *b;
    const int v = b->variant;
    if (v == VAR_KROPKI || v == VAR_XV || v == VAR_GT || v == VAR_CONSEC || v == VAR_EVENODD || v == VAR_FORTRESS ||
            v == VAR_DIAGCONSEC || v == VAR_PRIME || v == VAR_CIRCLES || v == VAR_HILO || v == VAR_DIFF || v == VAR_MINMAX ||
            v == VAR_PRODDOT || v == VAR_RATIO) {
        memset(tg.parity, 0, 81);
        memset(tg.consec, 0, 81);
        memset(tg.edge, 0, sizeof(tg.edge));
        memset(tg.dmark, 0, 81);
        for (int c = 0; c < 81; c++) {
            tg.parity[canon_cell(t, 9, c)] = b->parity[c];
            for (int dn = 0; dn < 2; dn++) {        /* its marks to the right and below, onto their turned edges */
                const int o = dn ? c + 9 : c + 1;
                if (o > 80 || (!dn && c % 9 == 8)) {
                    continue;
                }
                int m = v == VAR_CONSEC ? (b->consec[c] & (dn ? CONSEC_DOWN : CONSEC_RIGHT)) != 0
                        : dn ? EDGE_DOWN(b->edge[c]) : EDGE_RIGHT(b->edge[c]);
                if (!m || b->edge_kind == EDGE_FORT) {
                    continue;
                }
                const int a = canon_cell(t, 9, c), z = canon_cell(t, 9, o), lo = a < z ? a : z, hi = a + z - lo;
                if ((b->edge_kind == EDGE_GT || b->edge_kind == EDGE_MINMAX) && a != lo) {
                    m = 3 - m;                      /* (the sign turned round with its cells) */
                }
                if (v == VAR_CONSEC) {
                    tg.consec[lo] |= hi - lo == 1 ? CONSEC_RIGHT : CONSEC_DOWN;
                } else {
                    tg.edge[lo] |= hi - lo == 1 ? EDGE_PACK(m, 0) : EDGE_PACK(0, m);
                }
            }
            for (int dg = 0; dg < 2; dg++) {        /* its corner marks, down-right and down-left */
                const int o = dg ? c + 8 : c + 10;
                if (!(b->dmark[c] & (dg ? DMARK_DL : DMARK_DR))) {
                    continue;
                }
                const int a = canon_cell(t, 9, c), z = canon_cell(t, 9, o), lo = a < z ? a : z, hi = a + z - lo;
                tg.dmark[lo] |= hi - lo == 10 ? DMARK_DR : DMARK_DL;
            }
        }
    }
    for (int q = 0; q < b->nquads || q < b->nmx; q++) {   /* circles: their four cells' turned top-left */
        const int at = q < b->nquads ? b->quad_at[q] : b->mx_at[q];
        int top = 80;
        const int four[4] = {at, at + 1, at + 9, at + 10};
        for (int j = 0; j < 4; j++) {
            const int d = canon_cell(t, 9, four[j]);
            top = d < top ? d : top;
        }
        if (q < b->nquads) {
            tg.quad_at[q] = (uint8_t)top;
        }
        if (q < b->nmx) {
            tg.mx_at[q] = (uint8_t)top;
        }
    }
    if (v == VAR_SANDWICH || v == VAR_SKY || v == VAR_XSUM || v == VAR_FRAME || v == VAR_OUTSIDE || v == VAR_ROSSINI ||
            v == VAR_NROOMS || v == VAR_SKYSUM || v == VAR_PSKY || v == VAR_B9 || v == VAR_N9 || v == VAR_BF) {
        for (int s = 0; s < 18; s++) {              /* each line's clue onto the line it's turned onto */
            const int c0 = s < 9 ? s * 9 : s - 9, c1 = s < 9 ? c0 + 1 : c0 + 9;
            const int d0 = canon_cell(t, 9, c0), d1 = canon_cell(t, 9, c1);
            clue_set(&tg, d0 / 9 == d1 / 9 ? d0 / 9 : 9 + d0 % 9, clue_get(b, s));
        }
    }
    /* Little Killer, about the main diagonal: clue sides and ways swapped (as it is: nothing to do) */
    for (int k = 0; v == VAR_LK && t == 6 && k < b->nlk; k++) {
        tg.lk_from_top[k] = !b->lk_from_top[k];
        tg.lk_dir[k] = b->lk_dir[k] == LK_DOWN_LEFT ? LK_UP_RIGHT : b->lk_dir[k] == LK_UP_RIGHT ? LK_DOWN_LEFT
                       : LK_DOWN_RIGHT;
        for (int j = 0; j < b->lk_n[k]; j++) {
            tg.lk_cell[k][j] = (uint8_t)canon_cell(t, 9, b->lk_cell[k][j]);
        }
    }
    for (int q = 0; q < b->nclone; q++) {           /* Clone Sudoku: each area's cells turned, the shift with them */
        const int a0 = b->clone_cell[q][0], b0 = (a0 / 9 + b->clone_dr[q]) * 9 + a0 % 9 + b->clone_dc[q];
        const int ta = canon_cell(t, 9, a0), tb0 = canon_cell(t, 9, b0);
        for (int k = 0; k < b->clone_n[q]; k++) {
            tg.clone_cell[q][k] = (uint8_t)canon_cell(t, 9, b->clone_cell[q][k]);
        }
        tg.clone_dr[q] = (int8_t)(tb0 / 9 - ta / 9);
        tg.clone_dc[q] = (int8_t)(tb0 % 9 - ta % 9);
    }
    if (v == VAR_BATTEN) {                          /* Battenburg: each mark onto its turned block's top-left cell */
        memset(tg.bat, 0, 81);
        for (int c = 0; c < 72; c++) {
            if (!b->bat[c]) {
                continue;
            }
            int top = 80;
            const int four[4] = {c, c + 1, c + 9, c + 10};
            for (int j = 0; j < 4; j++) {
                const int d = canon_cell(t, 9, four[j]);
                top = d < top ? d : top;
            }
            tg.bat[top] = 1;
        }
    }
    if (v == VAR_CLOCK) {                           /* Clockface: the same, white and black swapped by a mirror */
        memset(tg.clk, 0, 81);
        for (int c = 0; c < 72; c++) {
            if (!b->clk[c]) {
                continue;
            }
            int top = 80;
            const int four[4] = {c, c + 1, c + 9, c + 10};
            for (int j = 0; j < 4; j++) {
                const int d = canon_cell(t, 9, four[j]);
                top = d < top ? d : top;
            }
            tg.clk[top] = (uint8_t)(t >= 4 ? CLOCK_CW + CLOCK_CCW - b->clk[c] : b->clk[c]);
        }
    }
    if (v == VAR_S9) {                              /* Search Nine: each arrow onto its turned cell, pointing where its */
        memset(tg.s9_dir, 0, 81);                   /* next cell was turned to */
        for (int c = 0; c < 81; c++) {
            const int to = sudoku_s9_cell(c, b->s9_dir[c], 1), a = canon_cell(t, 9, c);
            for (int w = S9_UP; to >= 0 && w <= S9_LEFT; w++) {
                if (sudoku_s9_cell(a, w, 1) == canon_cell(t, 9, to)) {
                    tg.s9_dir[a] = (uint8_t)w;
                }
            }
        }
    }
    sudoku_layout_texts(&tg, cages, (int)sizeof(cages), marks, thermos, (int)sizeof(thermos));
    sdx_puzzle_t p;
    memset(&p, 0, sizeof(p));
    p.variant = v;
    p.regions = "";
    p.cages = cages;
    p.marks = marks;
    p.thermos = thermos;
    return sdx_geom(&p, out);
}

/* canon_core: the symmetry table against every board's peers, the hash the same turned, mirrored and
 * renumbered, and different for a different puzzle */
static void test_canon(void)
{
    for (int v = 0; v < VAR_COUNT; v++) {
        const uint8_t sym = canon_symmetries(v);
        if (!sym) {
            continue;
        }
        const sudoku_geom_t *g = sudoku_geom(v);
        uint8_t real = 0;                           /* the turns that map the board's peers onto themselves */
        for (int t = 0; t < 8; t++) {
            bool ok = true;
            for (int a = 0; a < 81 && ok; a++) {
                for (int b = 0; b < 81 && ok; b++) {
                    if (a == b || a % 9 >= g->n || a / 9 >= g->n || b % 9 >= g->n || b / 9 >= g->n) {
                        continue;
                    }
                    ok = is_sudoku_geom_peer(g, a, b) ==
                         is_sudoku_geom_peer(g, canon_cell(t, g->n, a), canon_cell(t, g->n, b));
                }
            }
            real |= ok ? (uint8_t)(1u << t) : 0;
        }
        if (v == VAR_FLATMATES || v == VAR_159) {
            real &= 0x35;                           /* (their rules: above and below, column numbers: columns stay) */
        }
        if (v == VAR_PILL || (v != VAR_SANDWICH && (v == VAR_SKY || v == VAR_XSUM || v == VAR_FRAME ||
                              v == VAR_OUTSIDE || v == VAR_ROSSINI || v == VAR_NROOMS || v == VAR_SKYSUM ||
                              v == VAR_PSKY || v == VAR_B9 || v == VAR_LK))) {
            real &= 0x41;                           /* (a pill read left to right, clues left and above: kept so) */
        }
        CHECKF(sym == real, "%s: canon_symmetries 0x%02x, the board's 0x%02x", variant_name(v), sym, real);
        if (is_canon_layout(v)) {
            continue;                               /* (Jigsaw, Killer: with their layout, below) */
        }
        uint8_t giv[81] = {0}, sol[81];
        gen_level_t got;
        static sudoku_geom_t board;
        if (!sudoku_generate(v, GEN_EASY, 4242u + (uint32_t)v, giv, &board, &got)) {
            continue;
        }
        const uint64_t h = canon_hash(v, giv);
        uint32_t rng = 99u + (uint32_t)v;
        const int mode = canon_digits(v);
        for (int t = 0; t < 8; t++) {               /* every allowed turn, renumbered at random (as allowed): the same */
            if (!(sym >> t & 1)) {
                continue;
            }
            uint8_t perm[10] = {0}, tr[81] = {0};
            for (int d = 1; d <= g->n; d++) {
                perm[d] = (uint8_t)d;
            }
            /* any: every digit shuffled; Pairs: the four pairs (Flip and Flatmates: below; As is: none) */
            for (int d = mode == CANON_ANY ? g->n : 4; mode != CANON_FLATMATES && mode != CANON_ASIS && d > 1; d--) {
                rng = rng * 1103515245u + 12345u;
                const int j = 1 + (int)(rng >> 16) % d;
                const uint8_t x = perm[d];
                perm[d] = perm[j];
                perm[j] = x;
            }
            /* Quadro: odd among odd, even among even; Anti-Queen 9s: 1-8 any way, 9 kept */
            if (mode == CANON_PARITY || mode == CANON_FIX9) {
                for (int pass = 0; pass < 2; pass++) {
                    const uint8_t ODD[5] = {1, 3, 5, 7, 9}, EVEN[4] = {2, 4, 6, 8}, LOW[8] = {1, 2, 3, 4, 5, 6, 7, 8};
                    const uint8_t *set = mode == CANON_FIX9 ? LOW : pass ? EVEN : ODD;
                    const int n = mode == CANON_FIX9 ? 8 : pass ? 4 : 5;
                    if (mode == CANON_FIX9 && pass) {
                        break;
                    }
                    uint8_t sh[8];
                    memcpy(sh, set, (size_t)n);
                    for (int i = n - 1; i > 0; i--) {
                        rng = rng * 1103515245u + 12345u;
                        const int j = (int)(rng >> 16) % (i + 1);
                        const uint8_t x = sh[i];
                        sh[i] = sh[j];
                        sh[j] = x;
                    }
                    for (int i = 0; i < n; i++) {
                        perm[set[i]] = sh[i];
                    }
                }
            }
            for (int d = 1; mode == CANON_159 && d <= 9; d++) {      /* 159: 10 - d where the columns are mirrored */
                perm[d] = (uint8_t)(t == 2 || t == 4 ? 10 - d : d);
            }
            if (mode == CANON_FLATMATES) {          /* 2 3 4 6 7 8 shuffled; 1 and 9 swapped upside down; 5 kept */
                uint8_t fr[6] = {2, 3, 4, 6, 7, 8};
                for (int i = 5; i > 0; i--) {
                    rng = rng * 1103515245u + 12345u;
                    const int j = (int)(rng >> 16) % (i + 1);
                    const uint8_t x = fr[i];
                    fr[i] = fr[j];
                    fr[j] = x;
                }
                static const uint8_t FR[6] = {2, 3, 4, 6, 7, 8};
                for (int i = 0; i < 6; i++) {
                    perm[FR[i]] = fr[i];
                }
                perm[1] = t == 2 || t == 5 ? 9 : 1;
                perm[9] = (uint8_t)(10 - perm[1]);
            }
            for (int d = 1; mode == CANON_PAIRS && d <= 4; d++) {   /* ... each turned round or not; partners follow */
                rng = rng * 1103515245u + 12345u;
                const int to = (rng >> 16) & 1 ? 10 - perm[d] : perm[d];
                perm[d] = (uint8_t)to;
                perm[10 - d] = (uint8_t)(10 - to);
            }
            for (int d = 1; mode == CANON_FLIP && d <= 9; d++) {     /* Flip: as it is, or every digit d to 10 - d */
                perm[d] = (uint8_t)(t % 2 ? 10 - d : d);
            }
            for (int c = 0; c < 81; c++) {
                if (c % 9 < g->n && c / 9 < g->n) {
                    tr[canon_cell(t, g->n, c)] = perm[giv[c]];
                }
            }
            CHECKF(canon_hash(v, tr) == h, "%s: turn %d renumbered: another hash", variant_name(v), t);
            /* and still a puzzle of that variant: its rules kept (one solution, as the puzzle had) */
            CHECKF(sudoku_count_solutions(g, tr, 2) == 1, "%s: turn %d renumbered: not one solution any more",
                   variant_name(v), t);
        }
        if (v == VAR_FLATMATES || v == VAR_159) {   /* a quarter turn (not allowed: up isn't up any more): another */
            uint8_t q[81];
            for (int c = 0; c < 81; c++) {
                q[canon_cell(1, 9, c)] = giv[c];
            }
            CHECK(canon_hash(v, q) != h);
        }
        if (mode == CANON_FIX9) {                   /* Anti-Queen 9s: 8 and 9 swapped: another */
            uint8_t sw[81];
            for (int c = 0; c < 81; c++) {
                sw[c] = giv[c] == 8 ? 9 : giv[c] == 9 ? 8 : giv[c];
            }
            CHECK(canon_hash(v, sw) != h);
        }
        if (mode != CANON_ANY && mode != CANON_FIX9) {   /* a renumbering its rules don't allow (1 and 2 swapped): another */
            uint8_t sw[81];
            for (int c = 0; c < 81; c++) {
                sw[c] = giv[c] == 1 ? 2 : giv[c] == 2 ? 1 : giv[c];
            }
            CHECKF(canon_hash(v, sw) != h, "%s: 1 and 2 swapped, the same hash", variant_name(v));
        }
        CHECK(sudoku_solve(&board, giv, sol));     /* one more given: another puzzle, another hash */
        for (int c = 0; c < 81; c++) {
            if (!giv[c] && c % 9 < g->n && c / 9 < g->n) {
                giv[c] = sol[c];
                break;
            }
        }
        CHECKF(canon_hash(v, giv) != h, "%s: a given more, the same hash", variant_name(v));
    }
    CHECK(canon_hash(VAR_SANDWICH, (const uint8_t[81]) {0}) == 0);   /* (no hash: its clues aren't in the givens) */

    /* Jigsaw, Killer, Sumless Killer, Extra Regions: the board turned with the givens (regions, cages and sums),
     * renumbered at random (all but Killer): the same hash, and still one solution; another layout (relabelled
     * regions: the same; a sum changed, a cell out of its cage: another hash); and none without the layout */
    for (int v = 0; v < VAR_COUNT; v++) {           /* (every variant hashed with its layout) */
        if (!is_canon_layout(v)) {
            continue;
        }
        static sudoku_geom_t board, tb;
        uint8_t giv[81] = {0};
        gen_level_t got;
        CHECK(sudoku_generate(v, GEN_EASY, 4242u + (uint32_t)v, giv, &board, &got));
        const uint64_t h = canon_hash_geom(&board, giv);
        CHECK(h != 0 && canon_hash(v, giv) == 0);
        uint32_t rng = 7u + (uint32_t)v;
        for (int t = 0; t < 8; t++) {
            if (!(canon_symmetries(v) >> t & 1)) {
                continue;                           /* (Pill Arrows: two of the eight) */
            }
            uint8_t perm[10], tr[81] = {0}, map[81] = {0}, cage_of[81];
            for (int d = 0; d <= 9; d++) {
                perm[d] = (uint8_t)d;
            }
            const bool marks = v == VAR_KROPKI || v == VAR_XV;   /* (dots, X and V: the digits as they are too) */
            const bool lines = board.nthermos > 0;   /* (and lines') */
            for (int d = board.n; (is_jigsaw_variant(v) || v == VAR_SUMLESS || v == VAR_REGIONS) && d > 1; d--) {   /* (renumbered) */
                rng = rng * 1103515245u + 12345u;
                const int j = 1 + (int)(rng >> 16) % d;
                const uint8_t x = perm[d];
                perm[d] = perm[j];
                perm[j] = x;
            }
            for (int c = 0; c < 81; c++) {
                if (!board.used[c]) {
                    continue;                       /* (Jigsaw 7x7: turned as a 7x7) */
                }
                const int to = canon_cell(t, board.n, c);
                tr[to] = perm[giv[c]];
                map[to] = board.region[c];
                cage_of[to] = board.cage_of[c];
            }
            char mt[82];                            /* Kropki, XV: each mark onto the edge its two cells turned onto */
            memset(mt, 0, sizeof(mt));
            int mv[81] = {0};
            for (int c = 0; marks && c < 81; c++) {
                for (int dn = 0; dn < 2; dn++) {
                    const int o = dn ? c + 9 : c + 1, m = dn ? EDGE_DOWN(board.edge[c]) : EDGE_RIGHT(board.edge[c]);
                    if (!m || o > 80 || (!dn && c % 9 == 8)) {
                        continue;
                    }
                    const int a = canon_cell(t, 9, c), b = canon_cell(t, 9, o), lo = a < b ? a : b, hi = a + b - lo;
                    mv[lo] += hi - lo == 1 ? m : 3 * m;
                }
            }
            for (int c = 0; c < 81; c++) {
                mt[c] = (char)('0' + mv[c]);
            }
            static char lt[STATS_CAGES_LEN_T];      /* lines: each cell where it's turned to, in the line's order */
            int pos = 0;
            for (int l = 0; lines && l < board.nthermos; l++) {
                for (int j = 0; j < board.thermo_n[l]; j++) {
                    pos += snprintf(lt + pos, sizeof(lt) - (size_t)pos, "%s%d", j ? "," : l ? ";" : "",
                                    canon_cell(t, 9, board.thermo_cell[l][j]));
                }
            }
            const bool turned = !lines && !is_jigsaw_variant(v) && v != VAR_KILLER && v != VAR_SUMLESS && v != VAR_REGIONS &&
                                v != VAR_PRODUCT && v != VAR_CALC && v != VAR_DOUBLER;   /* (marks, circles, outside clues: turn_layout()) */
            uint16_t calc_vals[CAGES_MAX];          /* (Calcudoku Killer: each cage's number) */
            for (int k = 0; k < board.ncages; k++) {
                calc_vals[k] = board.cage_op[k] == MX_PROD ? board.cage_prod[k] : board.cage_op[k] == MX_SUM
                               ? board.cage_sum[k] : board.cage_dq[k];
            }
            const bool built = turned ? turn_layout(&board, t, &tb) : lines ? sudoku_geom_lines_text(v, lt, &tb)
                               : marks ? sudoku_geom_marks(v, mt, &tb) : is_jigsaw_variant(v) ? sudoku_geom_jigsaw_of(v, map, &tb)
                               : v == VAR_PRODUCT ? gen_geom_product(cage_of, board.cage_prod, board.ncages, &tb)
                               : v == VAR_CALC ? gen_geom_calc(cage_of, board.cage_op, calc_vals, board.ncages, &tb)
                               : v == VAR_DOUBLER ? gen_geom_doubler(cage_of, board.cage_sum, board.ncages, &tb)
                               : gen_geom_killer(cage_of, board.cage_sum, board.ncages, &tb);
            tb.variant = (uint8_t)v;                /* (Extra Regions: built as a Sumless Killer, as its text is) */
            CHECKF(built, "%s: turn %d: the board turned", variant_name(v), t);
            CHECKF(canon_hash_geom(&tb, tr) == h, "%s: turn %d: another hash", variant_name(v), t);
            CHECKF(sudoku_count_solutions(&tb, tr, 2) == 1, "%s: turn %d: not one solution any more", variant_name(v), t);
        }
        if (board.nlk || board.nquads || board.nmx || board.sandwich || board.edge_kind || board.consec_on ||
                v == VAR_EVENODD || v == VAR_DIAGCONSEC || v == VAR_PRIME || v == VAR_CIRCLES || v == VAR_HILO || (board.nthermos == 0 && !board.ncages && !is_jigsaw_variant(v))) {
            tb = board;                             /* marks, circles, clues: one of them changed: another hash */
            if (board.batten) {
                tb.bat[0] ^= 1;                     /* (a mark added, or taken away) */
            } else if (board.clockface) {
                tb.clk[0] = (uint8_t)(tb.clk[0] == CLOCK_CW ? CLOCK_CCW : CLOCK_CW);   /* (white for black, or one more) */
            } else if (board.s9) {
                int c = 0;
                while (c < 80 && !tb.s9_dir[c]) {
                    c++;
                }
                tb.s9_dir[c] = S9_NONE;             /* (an arrow gone) */
            } else if (board.nclone) {
                for (int c = 0; c < 81; c++) {
                    if (tb.clone_pair[c] != CLONE_NONE) {
                        tb.clone_pair[c] = CLONE_NONE;   /* (a cell out of its area) */
                        break;
                    }
                }
            } else if (board.nlk) {
                tb.lk_sum[0]++;
            } else if (board.nquads) {
                tb.quad_dig[0][0] = (uint8_t)(tb.quad_dig[0][0] % 9 + 1);
            } else if (board.nmx) {
                tb.mx_val[0]++;
            } else if (v == VAR_EVENODD || v == VAR_FORTRESS || v == VAR_PRIME || v == VAR_CIRCLES || v == VAR_HILO ||
                       v == VAR_MINMAX) {
                tb.parity[0] = (uint8_t)(tb.parity[0] ? PARITY_NONE : v == VAR_MINMAX ? PARITY_MAX : v == VAR_FORTRESS ? PARITY_FORT : v == VAR_PRIME ? PARITY_PRIME
                                         : v == VAR_CIRCLES ? PARITY_CIRCLE : v == VAR_HILO ? PARITY_LOW : PARITY_EVEN);
            } else if (v == VAR_CONSEC) {
                tb.consec[0] ^= CONSEC_RIGHT;
            } else if (v == VAR_DIAGCONSEC) {
                tb.dmark[0] ^= DMARK_DR;
            } else if (board.edge_kind) {
                tb.edge[0] = (uint16_t)(tb.edge[0] ^ 3);   /* (its mark to the right: another, or none) */
            } else {
                int lu = 0;
                while (lu < 17 && !clue_get(&board, lu)) {
                    lu++;
                }
                clue_set(&tb, lu, clue_get(&board, lu) + 1);
            }
            CHECKF(canon_hash_geom(&tb, giv) != h, "%s: its layout changed, the same hash", variant_name(v));
        }
        if (v == VAR_PILL) {                        /* mirrored left to right (its pills' numbers reversed): another */
            uint8_t tr[81] = {0};
            static char lt[STATS_CAGES_LEN_T];
            int pos = 0;
            for (int c = 0; c < 81; c++) {
                tr[canon_cell(4, 9, c)] = giv[c];
            }
            for (int l = 0; l < board.nthermos; l++) {   /* (each pill's cells in reading order again) */
                for (int j = 0; j < board.thermo_n[l]; j++) {
                    const int at = j < 2 ? 1 - j : j;
                    pos += snprintf(lt + pos, sizeof(lt) - (size_t)pos, "%s%d", j ? "," : l ? ";" : "",
                                    canon_cell(4, 9, board.thermo_cell[l][at]));
                }
            }
            const bool across = board.thermo_cell[0][1] == board.thermo_cell[0][0] + 1;
            if (across && sudoku_geom_lines_text(v, lt, &tb)) {
                CHECK(canon_hash_geom(&tb, tr) != h);
            }
        }
        if (board.nthermos > 0) {                   /* its first line read backwards: the same where its way doesn't matter */
            static char lt[STATS_CAGES_LEN_T];
            int pos = 0;
            for (int l = 0; l < board.nthermos; l++) {
                for (int j = 0; j < board.thermo_n[l]; j++) {
                    const int at = l ? j : board.thermo_n[l] - 1 - j;
                    pos += snprintf(lt + pos, sizeof(lt) - (size_t)pos, "%s%d", j ? "," : l ? ";" : "",
                                    board.thermo_cell[l][at]);
                }
            }
            const bool one_way = v == VAR_THERMO || v == VAR_SLOW || v == VAR_ARROW || v == VAR_PILL || v == VAR_AVG;
            if (sudoku_geom_lines_text(v, lt, &tb)) {   /* (a line its kind can't have backwards: refused) */
                CHECKF((canon_hash_geom(&tb, giv) == h) == !one_way, "%s: a line backwards: %s hash", variant_name(v),
                       one_way ? "the same" : "another");
            } else {
                CHECKF(one_way, "%s: a line backwards refused", variant_name(v));
            }
        } else if (is_jigsaw_variant(v)) {          /* the regions numbered another way: the same */
            uint8_t map[81];
            for (int c = 0; c < 81; c++) {
                map[c] = (uint8_t)((board.region[c] + 4) % board.n);
            }
            CHECK(sudoku_geom_jigsaw_of(v, map, &tb) && canon_hash_geom(&tb, giv) == h);
        } else if (v == VAR_KROPKI || v == VAR_XV) {   /* a mark changed, digits 1 and 2 swapped: another */
            tb = board;
            for (int c = 0; c < 81; c++) {
                if (EDGE_RIGHT(tb.edge[c]) && c % 9 < 8) {
                    tb.edge[c] = EDGE_PACK(EDGE_RIGHT(tb.edge[c]) == 1 ? 2 : 1, EDGE_DOWN(tb.edge[c]));
                    break;
                }
            }
            CHECKF(canon_hash_geom(&tb, giv) != h, "%s: a mark changed, the same hash", variant_name(v));
            uint8_t sw[81];
            for (int c = 0; c < 81; c++) {
                sw[c] = giv[c] == 1 ? 2 : giv[c] == 2 ? 1 : giv[c];
            }
            CHECKF(canon_hash_geom(&board, sw) != h, "%s: 1 and 2 swapped, the same hash", variant_name(v));
        } else if (v == VAR_KILLER || v == VAR_PRODUCT || v == VAR_CALC) {   /* a cage's sum or product changed: another */
            tb = board;
            if (v == VAR_CALC) {                    /* (its number, or its operation) */
                tb.cage_dq[0] = (uint8_t)(tb.cage_dq[0] + 1);
                tb.cage_sum[0] = (uint8_t)(tb.cage_sum[0] + (tb.cage_op[0] == MX_SUM));
                tb.cage_prod[0] = (uint16_t)(tb.cage_prod[0] + (tb.cage_op[0] == MX_PROD ? 256 : 0));
                CHECKF(canon_hash_geom(&tb, giv) != h, "%s: a number changed, the same hash", variant_name(v));
                tb = board;
                tb.cage_op[0] = tb.cage_op[0] == MX_SUM ? MX_PROD : MX_SUM;
            } else if (v == VAR_PRODUCT) {
                tb.cage_prod[0] = (uint16_t)(tb.cage_prod[0] + 256);   /* (its high byte) */
            } else {
                tb.cage_sum[0]++;
            }
            CHECKF(canon_hash_geom(&tb, giv) != h, "%s: a clue changed, the same hash", variant_name(v));
        } else if (v == VAR_SUMLESS || v == VAR_REGIONS) {                                    /* a cell taken out of its cage (or region): another */
            tb = board;
            for (int c = 0; c < 81; c++) {
                if (tb.cage_of[c] != CAGE_NONE) {
                    tb.cage_of[c] = CAGE_NONE;
                    break;
                }
            }
            CHECKF(canon_hash_geom(&tb, giv) != h, "%s: a cell out of its cage, the same hash", variant_name(v));
        }
        CHECK(canon_hash_geom(sudoku_geom(VAR_CLASSIC), giv) != h);   /* (the givens alone, as Classic: another) */
    }
    int dup = 0;                                     /* the built-in puzzles: how many are turned copies */
    static uint64_t seen[PUZZLE_COUNT];
    for (int i = 0; i < PUZZLE_COUNT; i++) {
        uint8_t cells[81];
        puzzle_load((uint16_t)i, cells);
        seen[i] = canon_hash(VAR_CLASSIC, cells);
        CHECKF(puzzle_canon((uint16_t)i) == seen[i], "puzzle %d: puzzles_canon.c stale (make -C tests canon)", i);
        for (int j = 0; j < i; j++) {
            dup += seen[j] == seen[i];
        }
    }
    printf("    (built-in puzzles that are another one turned, mirrored or renumbered: %d)\n", dup);
}

/* search_core: every word somewhere, any order, any case */
static void test_search(void)
{
    CHECK(is_search_match("gnome 2 easy", "Gnome 2 Easy #14 Classic"));
    CHECK(is_search_match("EASY gnome", "Gnome 2 Easy #14 Classic"));
    CHECK(is_search_match("  killer   hard ", "Killer Hard #12 Killer Hard"));
    CHECK(is_search_match("#14", "Gnome 2 Easy #14 Classic"));
    CHECK(is_search_match("x-sud", "X-Sudoku Hard #3 X-Sudoku Hard"));
    CHECK(!is_search_match("gnome 3", "Gnome 2 Easy #14 Classic"));   /* (every word must be there) */
    CHECK(!is_search_match("killer expert", "Killer Hard #12 Killer Hard"));
    CHECK(!is_search_match("", "Gnome 2 Easy #14 Classic"));          /* (no words: nothing) */
    CHECK(!is_search_match("   ", "Classic"));
    CHECK(is_search_match("daily", "Daily X-Sudoku Hard, 18 Nov X-Sudoku Hard"));
    /* a number is a whole number: not a digit inside another one, a date or a puzzle number */
    CHECK(is_search_match("gnome 2", "Gnome 2 Easy #14 Classic"));
    CHECK(!is_search_match("gnome 2", "Gnome 3 Easy #12 Classic"));
    CHECK(!is_search_match("2", "Claude Gnome 3 Very Hard #100 Classic  Sun 29 Nov 2026"));
    CHECK(is_search_match("2026", "Claude Easy #1 Classic  Sun 29 Nov 2026"));
    CHECK(is_search_match("14", "Gnome 2 Easy #14 Classic"));
    CHECK(!is_search_match("#2", "Gnome 2 Easy #14 Classic"));   /* ("#" first: a puzzle number) */
    CHECK(!is_search_match("#1", "Gnome 2 Easy #14 Classic"));
    CHECK(is_search_match("18 nov", "Daily X-Sudoku Hard, 18 Nov X-Sudoku Hard"));
}

/* avatar_search_core: an emoji found by its name or a keyword, from the start of a word */
static void test_avatar_search(void)
{
    static uint16_t found[AVATAR_WORD_COUNT];
    CHECK(!strcmp(avatar_words(0), "grinning face: cheerful, cheery, grin, happy, laugh, nice, smile, smiling, teeth"));
    CHECK(!strcmp(avatar_words(-1), "") && !strcmp(avatar_words(AVATAR_WORD_COUNT), ""));
    int n = avatar_search("robot", found, AVATAR_WORD_COUNT);
    CHECKF(n == 1 && !strncmp(avatar_words(found[0]), "robot", 5), "robot: %d found", n);
    n = avatar_search("happy", found, AVATAR_WORD_COUNT);
    CHECKF(n >= 10 && found[0] == 0, "happy: %d found, the grinning face first", n);   /* (a keyword, not a name) */
    n = avatar_search("flag japan", found, AVATAR_WORD_COUNT);
    CHECKF(n >= 1, "flag japan: %d found", n);
    CHECK(avatar_search("FLAG Jap", found, AVATAR_WORD_COUNT) == n);   /* (any case, a word's start) */
    CHECK(is_avatar_match("cat", "cat face: animal, face"));
    CHECK(!is_avatar_match("cat", "duplicate: copy"));                 /* (inside a word: no) */
    CHECK(!is_avatar_match("ant", "elephant: animal"));
    CHECK(is_avatar_match("ant", "ant: insect"));
    CHECK(!is_avatar_match("", "robot") && !is_avatar_match("   ", "robot"));
    CHECK(avatar_search("zzzqqq", found, AVATAR_WORD_COUNT) == 0);
    CHECK(avatar_search("face", found, 3) > 3);                        /* (all counted, max kept) */
}

/* avatar_tones: each toned version back to its avatar and tone, and each avatar in a tone to it */
static void test_avatar_tones(void)
{
    CHECK(AVATAR_BASE_COUNT == AVATAR_WORD_COUNT);
    int bad = 0, prev_base = -1, prev_tone = 0;
    for (int t = 0; t < AVATAR_TONED; t++) {
        const int b = avatar_tone_base(t), tone = avatar_tone_of(t);
        bad += b < 0 || b >= AVATAR_BASE_COUNT || tone < 1 || tone > AVATAR_TONES;
        bad += b < prev_base || (b == prev_base && tone <= prev_tone);   /* (sorted: the lookup's search) */
        bad += avatar_in_tone(b, tone) != AVATAR_BASE_COUNT + t;
        int got;
        bad += avatar_untoned(AVATAR_BASE_COUNT + t, &got) != b || got != tone;
        prev_base = b;
        prev_tone = tone;
    }
    CHECKF(bad == 0, "every toned version and back: %d wrong", bad);
    CHECK(avatar_in_tone(0, 3) == 0);                  /* (the grinning face: no tones, itself) */
    CHECK(avatar_in_tone(5, 0) == 5);                  /* (tone 0: as it is) */
    int tone = -1;
    CHECK(avatar_untoned(7, &tone) == 7 && tone == 0);
    CHECK(avatar_tone_base(-1) == -1 && avatar_tone_of(AVATAR_TONED) == 0);
    /* the waving hand (the People group's first) has all five */
    int wave = -1;
    for (int i = 0; i < AVATAR_WORD_COUNT && wave < 0; i++) {
        wave = !strncmp(avatar_words(i), "waving hand", 11) ? i : -1;
    }
    for (int k = 1; wave >= 0 && k <= AVATAR_TONES; k++) {
        CHECKF(avatar_in_tone(wave, k) >= AVATAR_BASE_COUNT, "waving hand in tone %d", k);
    }
}

/* plays_search_core: a recorded solve found by its player, puzzle, variant, level and day */
static void test_plays_search(void)
{
    const char *tz = getenv("TZ");
    char old_tz[64];
    snprintf(old_tz, sizeof(old_tz), "%s", tz ? tz : "");
    setenv("TZ", "UTC0", 1);
    tzset();
    char text[256], name[64];
    const int64_t when = 1795824000;                /* Sat 28 Nov 2026, 00:00 UTC */
    /* a built-in puzzle: the list's name for it */
    const uint16_t first = puzzle_collection(1)->first;
    plays_row_words_t w = {.player = "Ana", .puzzle = (uint16_t)(first + 13), .variant = -1, .level = -1,
                           .finished_at = when
                          };
    snprintf(name, sizeof(name), "%s #14", puzzle_collection(1)->name);
    plays_search_text(&w, text, sizeof(text));
    CHECKF(strstr(text, name) && strstr(text, "Ana") && strstr(text, "Sat 28 Nov 2026"), "built-in: %s", text);
    CHECK(is_plays_search_match("ana nov", &w));
    CHECK(is_plays_search_match("#14 2026", &w));
    CHECK(!is_plays_search_match("2", &w));          /* (not the 2 of "2026", nor the 28) */
    CHECK(is_plays_search_match("classic", &w));
    CHECK(!is_plays_search_match("ben", &w));
    CHECK(!is_plays_search_match("no notes", &w));
    CHECK(!is_plays_search_match("", &w));
    /* made on the board, the no-notes challenge */
    w = (plays_row_words_t) {
        .player = "Ben", .puzzle = PUZZLE_GEN_BASE + 3, .variant = VAR_TORUS, .level = GEN_HARD,
        .finished_at = when, .flags = GAME_FLAG_NO_NOTES
    };
    CHECK(is_plays_search_match("toroidal hard", &w));
    CHECK(is_plays_search_match("new #3", &w));
    CHECK(is_plays_search_match("no notes ben", &w));
    CHECK(!is_plays_search_match("toroidal expert", &w));
    /* a daily one, an imported one, one typed in */
    w = (plays_row_words_t) {
        .player = "Ana", .puzzle = PUZZLE_GEN_BASE + 9, .variant = VAR_KILLER, .level = GEN_MEDIUM,
        .day = "2026-11-18"
    };
    plays_search_text(&w, text, sizeof(text));
    CHECKF(is_plays_search_match("daily killer 18 nov", &w), "daily: %s", text);
    w = (plays_row_words_t) {
        .player = "Ana", .puzzle = PUZZLE_GEN_BASE + 40, .variant = VAR_TORUS, .level = GEN_EASY,
        .import_name = "variant-examples", .import_number = 85
    };
    CHECK(is_plays_search_match("variant-examples #85", &w));
    CHECK(is_plays_search_match("toroidal", &w));
    w = (plays_row_words_t) {
        .player = "Ana", .puzzle = PUZZLE_GEN_BASE + 41, .variant = VAR_CLASSIC, .level = -1,
        .source = "My puzzles", .number = 3
    };
    CHECK(is_plays_search_match("my puzzles #3", &w));
    CHECK(!is_plays_search_match("date", &w));      /* (no day solved: no words for it) */
    if (tz) {
        setenv("TZ", old_tz, 1);
    } else {
        unsetenv("TZ");
    }
    tzset();
}

/* gen_bits.h's tables: each entry as the builtins say */
static void test_bits(void)
{
    int bad = 0;
    for (unsigned m = 0; m < 1024; m++) {
        bad += gen_popcount(m) != __builtin_popcount(m);
        bad += m && gen_lowest(m) != __builtin_ctz(m);
        bad += m && gen_highest(m) != 31 - __builtin_clz(m);
    }
    CHECKF(bad == 0, "gen_bits.h: %d entries wrong", bad);
}

static void test_geometry(void)
{
    static const struct { int variant, n, ncells, nunits, peers0; } G[] = {
        {VAR_CLASSIC, 9, 81, 27, 20}, {VAR_X, 9, 81, 29, 26}, {VAR_HYPER, 9, 81, 31, 20},
        {VAR_MINI, 6, 36, 18, 12},     {VAR_KIDS, 4, 16, 12, 7},       {VAR_MINI8, 8, 64, 24, 17},
        {VAR_KING, 9, 81, 27, 20},     {VAR_NONCONSEC, 9, 81, 27, 20}, {VAR_DISJOINT, 9, 81, 36, 24},
        {VAR_ASTERISK, 9, 81, 28, 20}, {VAR_CENTERDOT, 9, 81, 28, 20}, {VAR_GIRANDOLA, 9, 81, 28, 26},
        {VAR_159, 9, 81, 27, 20}, {VAR_ANTIDIAG, 9, 81, 27, 20}, {VAR_PERCENT, 9, 81, 30, 20},
        {VAR_CLOCK, 9, 81, 27, 20},
        {VAR_CHESS, 9, 81, 27, 20},     {VAR_MAGIC, 9, 81, 27, 20}, {VAR_FLATMATES, 9, 81, 27, 20},
        {VAR_PSYM, 9, 81, 27, 20},      {VAR_QUADRO, 9, 81, 27, 20}, {VAR_AQ9, 9, 81, 27, 20},
        {VAR_MIRACLE, 9, 81, 27, 20},
    };
    for (size_t i = 0; i < sizeof(G) / sizeof(G[0]); i++) {
        const sudoku_geom_t *g = sudoku_geom(G[i].variant);
        CHECKF(g->n == G[i].n, "%s n %d", variant_name(G[i].variant), g->n);
        CHECKF(g->ncells == G[i].ncells, "%s ncells %d", variant_name(G[i].variant), g->ncells);
        CHECKF(g->nunits == G[i].nunits, "%s nunits %d", variant_name(G[i].variant), g->nunits);
        CHECKF(g->npeers[0] == G[i].peers0, "%s peers of cell 0: %d", variant_name(G[i].variant), g->npeers[0]);
        for (int k = 0; k < g->ncells; k++) {       /* boxes / regions: n cells each */
            int c = g->cells[k], cnt = 0;
            for (int j = 0; j < g->ncells; j++) {
                cnt += g->region[g->cells[j]] == g->region[c];
            }
            CHECK(cnt == g->n);
        }
    }
    /* X: the corner sees its diagonal too (6 beyond its box); Hyper: cell (1,1) its window (3 more) */
    CHECKF(sudoku_geom(VAR_HYPER)->npeers[10] == 23, "Hyper peers of cell 10: %d", sudoku_geom(VAR_HYPER)->npeers[10]);
    CHECK(is_sudoku_geom_on_diag(sudoku_geom(VAR_X), 80) && !is_sudoku_geom_on_diag(sudoku_geom(VAR_X), 1));
    CHECK(strcmp(variant_name(VAR_KIDS), "Kids 4x4") == 0);
    /* Anti-King: cell 2 (row 0, column 2) touches (1, 3) diagonally, outside its box */
    /* Chess Sudoku: r5c5 sees 20 in its units and 8 knight's moves (its 4 corners are in its box); r4c4 20, 6 knight's
     * moves outside its box and 3 corners */
    CHECKF(sudoku_geom(VAR_CHESS)->npeers[30] == 29, "Chess Sudoku peers of cell 30: %d", sudoku_geom(VAR_CHESS)->npeers[30]);
    CHECKF(sudoku_geom(VAR_CHESS)->npeers[40] == 28, "Chess Sudoku peers of cell 40: %d", sudoku_geom(VAR_CHESS)->npeers[40]);
    /* Miracle: Chess Sudoku's peers, and its neighbours never 1 apart */
    CHECK(sudoku_geom(VAR_MIRACLE)->npeers[40] == 28 && sudoku_geom(VAR_MIRACLE)->consec_on &&
          strcmp(variant_name(VAR_MIRACLE), "Miracle") == 0);
    CHECKF(sudoku_geom(VAR_KING)->npeers[2] == 21, "Anti-King peers of cell 2: %d", sudoku_geom(VAR_KING)->npeers[2]);
    CHECK(is_sudoku_geom_peer(sudoku_geom(VAR_KING), 2, 12) && !is_sudoku_geom_peer(sudoku_geom(VAR_CLASSIC), 2, 12));
    /* Disjoint: cell 0's group is the top-left cell of every box */
    CHECK(is_sudoku_geom_peer(sudoku_geom(VAR_DISJOINT), 0, 30) && is_sudoku_geom_peer(sudoku_geom(VAR_DISJOINT), 0, 60));
    /* Asterisk: its cell 13 sees the six others it shares no row, column or box with */
    CHECKF(sudoku_geom(VAR_ASTERISK)->npeers[13] == 26, "Asterisk peers of cell 13: %d",
           sudoku_geom(VAR_ASTERISK)->npeers[13]);
    CHECK(is_sudoku_geom_tinted(sudoku_geom(VAR_ASTERISK), 40) && !is_sudoku_geom_tinted(sudoku_geom(VAR_ASTERISK), 41));
    /* Center Dot: the centre of box 1 (cell 10) sees the eight other centres, four of them new */
    CHECKF(sudoku_geom(VAR_CENTERDOT)->npeers[10] == 24, "Center Dot peers of cell 10: %d",
           sudoku_geom(VAR_CENTERDOT)->npeers[10]);
    CHECK(is_sudoku_geom_peer(sudoku_geom(VAR_CENTERDOT), 10, 70) && !is_sudoku_geom_peer(sudoku_geom(VAR_CLASSIC), 10, 70));
    CHECK(is_sudoku_geom_tinted(sudoku_geom(VAR_CENTERDOT), 40) && !is_sudoku_geom_tinted(sudoku_geom(VAR_CENTERDOT), 41));
    CHECK(sudoku_line_group(LINE_ENTROPIC, 3) == 0 && sudoku_line_group(LINE_ENTROPIC, 4) == 1 &&
          sudoku_line_group(LINE_MODULAR, 4) == 1 && sudoku_line_group(LINE_MODULAR, 9) == 0);
    CHECK(sudoku_geom(VAR_NONCONSEC)->consec_on && strcmp(variant_name(VAR_NONCONSEC), "Non-Consecutive") == 0);
    CHECK(sudoku_geom(VAR_KIDS)->box_w == 2 && sudoku_geom(VAR_KIDS)->box_h == 2);
    /* X-Sums: the first digits a clue allows (1: just 1; 2: none; 3: 2 (2 + 1); 45: just 9) */
    CHECK(sudoku_xsum_firsts(1) == 1u << 1 && sudoku_xsum_firsts(2) == 0 && sudoku_xsum_firsts(3) == 1u << 2);
    CHECK(sudoku_xsum_firsts(45) == 1u << 9 && (sudoku_xsum_firsts(10) >> 3 & 1) && !(sudoku_xsum_firsts(10) >> 1 & 1));
    static sudoku_geom_t b;
    CHECK(!sudoku_geom_xsum_text("2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b));   /* (2 can't be made) */
    CHECK(sudoku_geom_xsum_text("1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,45", &b) && b.allow[0] == 1u << 1 &&
          b.allow[8] == 1u << 9);                   /* row 1 starts with 1; column 9 with 9 */
    uint8_t v[81] = {0};
    v[0] = 3;
    v[1] = 4;
    v[2] = 2;
    CHECK(sudoku_xsum_of(v, 0) == 9 && sudoku_xsum_of(v, 9) == 0);
    /* Palindrome: the ends of 0,10,20 hold one digit, so they mustn't see each other (0 and 20 share a box) */
    CHECK(!sudoku_geom_lines_text(VAR_PALINDROME, "0,10,20", &b));
    CHECK(!sudoku_geom_lines_text(VAR_PALINDROME, "0,10,20,30", &b));   /* (10 and 20: one box) */
    CHECK(sudoku_geom_lines_text(VAR_PALINDROME, "2,12,22", &b) && b.line_kind == LINE_PALINDROME);
    memset(v, 0, 81);
    v[2] = 7;                                       /* its first cell: its last is 7 too */
    CHECK(is_sudoku_fits(&b, v, 22, 7) && !is_sudoku_fits(&b, v, 22, 5) && is_sudoku_fits(&b, v, 12, 5));
    /* Region Sum Lines: in one box only isn't a line; two boxes' parts add up the same */
    CHECK(!sudoku_geom_lines_text(VAR_REGIONSUM, "0,1,2", &b));
    CHECK(sudoku_geom_lines_text(VAR_REGIONSUM, "1,2,3,4", &b) && b.line_kind == LINE_REGIONSUM);
    memset(v, 0, 81);
    v[1] = 2;
    v[2] = 6;
    v[3] = 5;
    int part[9];
    bool full[9];
    CHECK(sudoku_regionsum_parts(&b, 0, v, part, full) == 2 && part[0] == 8 && full[0] && part[1] == 5 && !full[1]);
    CHECK(is_sudoku_fits(&b, v, 4, 3) && !is_sudoku_fits(&b, v, 4, 4));
    /* Zipper: 2,12,22 (odd): r1c3 + r3c5 = r2c4; with a 7 in the middle and a 3 at one end, the other is 4 */
    CHECK(sudoku_geom_lines_text(VAR_ZIPPER, "2,12,22", &b) && b.line_kind == LINE_ZIPPER && !(b.allow[12] >> 1 & 1));
    memset(v, 0, 81);
    v[12] = 7;
    v[2] = 3;
    CHECK(is_sudoku_fits(&b, v, 22, 4) && !is_sudoku_fits(&b, v, 22, 5));
    /* Between: circles 0 and 2, r1c2 between them; with a 3 and an 8 at the ends, 4..7 */
    CHECK(!sudoku_geom_lines_text(VAR_BETWEEN, "0,1", &b));
    CHECK(sudoku_geom_lines_text(VAR_BETWEEN, "0,10,2", &b));
    memset(v, 0, 81);
    v[0] = 3;
    v[2] = 8;
    CHECK(is_sudoku_fits(&b, v, 10, 5) && !is_sudoku_fits(&b, v, 10, 9) && !is_sudoku_fits(&b, v, 10, 2));
    memset(v, 0, 81);
    v[0] = 8;
    v[10] = 9;                                      /* the far circle can't put a 9 between them */
    CHECK(!is_sudoku_fits(&b, v, 2, 1));
    /* Entropic: 0,10,20,30: r1c1 a 2 (low), r2c2 a 5 (middle): r3c3 high, r4c4 low like r1c1 */
    CHECK(!sudoku_geom_lines_text(VAR_ENTROPIC, "0,10", &b));
    CHECK(sudoku_geom_lines_text(VAR_ENTROPIC, "0,10,20,30", &b));
    memset(v, 0, 81);
    v[0] = 2;
    v[10] = 5;
    CHECK(is_sudoku_fits(&b, v, 20, 8) && !is_sudoku_fits(&b, v, 20, 4) && !is_sudoku_fits(&b, v, 20, 1));
    CHECK(is_sudoku_fits(&b, v, 30, 3) && !is_sudoku_fits(&b, v, 30, 6) && !is_sudoku_fits(&b, v, 30, 9));
    /* Modular: the same line, r1c1 a 2 (2 5 8), r2c2 a 4 (1 4 7): r3c3 is 3, 6 or 9 */
    CHECK(sudoku_geom_lines_text(VAR_MODULAR, "0,10,20,30", &b));
    v[10] = 4;
    CHECK(is_sudoku_fits(&b, v, 20, 6) && !is_sudoku_fits(&b, v, 20, 7) && is_sudoku_fits(&b, v, 30, 5) &&
          !is_sudoku_fits(&b, v, 30, 3));
    /* Argyle: its lines (8, 5, 8, 5 cells each way); r1c2 and r8c9 share a line (and no row, column or box) */
    uint8_t al[9];
    CHECK(sudoku_argyle_line(0, al) == 8 && al[0] == 1 && al[7] == 71 && sudoku_argyle_line(1, al) == 5 &&
          al[4] == 44 && sudoku_argyle_line(4, al) == 8 && al[0] == 7 && al[7] == 63 && sudoku_argyle_line(7, al) == 5);
    memset(v, 0, 81);
    v[1] = 6;
    CHECK(!is_sudoku_fits(sudoku_geom(VAR_ARGYLE), v, 71, 6) && is_sudoku_fits(sudoku_geom(VAR_CLASSIC), v, 71, 6));
    /* Fortress: r1c1 grey, r1c2 white: r1c1 beats it, never a 1; r1c2 never a 9; two greys: no sign */
    char fm[82];
    memset(fm, '.', 81);
    fm[81] = 0;
    fm[0] = fm[9] = 'f';
    CHECK(sudoku_geom_marks(VAR_FORTRESS, fm, &b) && b.edge_kind == EDGE_FORT && EDGE_RIGHT(b.edge[0]) == MARK_MORE &&
          EDGE_DOWN(b.edge[0]) == MARK_NONE && !(b.allow[0] >> 1 & 1) && !(b.allow[1] >> 9 & 1));
    memset(v, 0, 81);
    v[1] = 6;
    CHECK(is_sudoku_fits(&b, v, 0, 7) && !is_sudoku_fits(&b, v, 0, 5) && is_sudoku_fits(&b, v, 9, 5));
    char fm2[82];
    CHECK(sudoku_marks_text(&b, fm2, sizeof(fm2)) && !strcmp(fm, fm2));
    /* Dutch Whispers: r1c1 a 5 leaves r1c2 1 or 9 (German: nothing); a 3 leaves 7, 8, 9 */
    CHECK(sudoku_geom_lines_text(VAR_DUTCH, "0,1,2", &b) && b.line_kind == LINE_DUTCH && (b.allow[1] >> 5 & 1));
    memset(v, 0, 81);
    v[0] = 5;
    CHECK(is_sudoku_fits(&b, v, 1, 1) && is_sudoku_fits(&b, v, 1, 9) && !is_sudoku_fits(&b, v, 1, 2) &&
          !is_sudoku_fits(&b, v, 1, 8));
    v[0] = 3;
    CHECK(is_sudoku_fits(&b, v, 1, 7) && !is_sudoku_fits(&b, v, 1, 6));
    /* Parity: r1c1 a 4: r1c2 odd, then r1c3 even */
    CHECK(sudoku_geom_lines_text(VAR_PARITY, "0,1,2", &b) && b.line_kind == LINE_PARITY);
    memset(v, 0, 81);
    v[0] = 4;
    CHECK(is_sudoku_fits(&b, v, 1, 7) && !is_sudoku_fits(&b, v, 1, 6));
    v[1] = 7;
    CHECK(is_sudoku_fits(&b, v, 2, 2) && !is_sudoku_fits(&b, v, 2, 3));
    /* Slow Thermo: 18,28,38 crosses from box 1 to box 5 at r3c1-r4c2 (no shared row, column or box: may repeat),
     * then r4c2-r5c3 share box 4 (must rise); so r3c1 is 1-8, r5c3 2-9 */
    CHECK(sudoku_geom_lines_text(VAR_SLOW, "18,28,38", &b) && b.line_kind == LINE_SLOW);
    CHECK(!(b.allow[18] >> 9 & 1) && (b.allow[18] >> 8 & 1) && !(b.allow[38] >> 1 & 1) && (b.allow[38] >> 2 & 1));
    memset(v, 0, 81);
    v[18] = 4;
    CHECK(is_sudoku_fits(&b, v, 28, 4) && is_sudoku_fits(&b, v, 28, 6) && !is_sudoku_fits(&b, v, 28, 3));
    v[28] = 4;
    CHECK(!is_sudoku_fits(&b, v, 38, 4) && is_sudoku_fits(&b, v, 38, 5));
    CHECK(sudoku_geom_lines_text(VAR_THERMO, "18,28,38", &b));   /* (Thermo: rises at every step) */
    memset(v, 0, 81);
    v[18] = 4;
    CHECK(!is_sudoku_fits(&b, v, 28, 4));
    /* Outside: row 1's first three hold 3 and 7; with r1c1 = 3 and r1c2 = 5, r1c3 is 7; 7 isn't further on */
    CHECK(!sudoku_geom_outside_text("1234,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b));
    CHECK(sudoku_geom_outside_text("37,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b) && !(b.allow[5] >> 7 & 1) &&
          (b.allow[2] >> 7 & 1));
    memset(v, 0, 81);
    v[0] = 3;
    v[1] = 5;
    CHECK(is_sudoku_fits(&b, v, 2, 7) && !is_sudoku_fits(&b, v, 2, 8));
    /* Rossini: row 1 rising: r1c1 at most 7, r1c3 at least 3; with 2 and 6 in r1c1, r1c3, r1c2 is 3 to 5 */
    CHECK(sudoku_geom_rossini_text("1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b) && !(b.allow[0] >> 8 & 1) &&
          !(b.allow[2] >> 2 & 1));
    memset(v, 0, 81);
    v[0] = 2;
    v[2] = 6;
    CHECK(is_sudoku_fits(&b, v, 1, 4) && !is_sudoku_fits(&b, v, 1, 7) && !is_sudoku_fits(&b, v, 1, 1));
    /* (no arrow on column 1: 2, 4 down it can't be followed by a 5..9 in r3c1) */
    memset(v, 0, 81);
    v[0] = 2;
    v[9] = 4;
    CHECK(!is_sudoku_fits(&b, v, 18, 7) && is_sudoku_fits(&b, v, 18, 1));
    /* Diagonal Non-Consecutive: a 5 in r2c2 keeps 4 and 6 out of r1c1, not out of r1c2 */
    memset(v, 0, 81);
    v[10] = 5;
    CHECK(!is_sudoku_fits(sudoku_geom(VAR_DIAGNC), v, 0, 4) && is_sudoku_fits(sudoku_geom(VAR_DIAGNC), v, 1, 4) &&
          is_sudoku_fits(sudoku_geom(VAR_CLASSIC), v, 0, 4));
    /* Frame: 6 is 1 + 2 + 3, 24 is 7 + 8 + 9; 5 and 25 can't be made */
    CHECK(!sudoku_geom_frame_text("5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b));
    CHECK(sudoku_geom_frame_text("6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,24", &b) && b.allow[0] == 0xE &&
          b.allow[1] == 0xE && b.allow[26] == 0x380);
}

static void test_builtin(void)
{
    uint8_t g[81], sol[81];
    int unique = 0;
    const sudoku_geom_t *G = sudoku_geom(VAR_CLASSIC);
    for (int id = 0; id < PUZZLE_COUNT; id++) {
        puzzle_load((uint16_t)id, g);
        int n = sudoku_count_solutions(G, g, 2);
        CHECKF(n == 1, "puzzle %d has %d solutions", id, n);
        if (n != 1) {
            continue;
        }
        unique++;
        CHECKF(sudoku_solve(G, g, sol) && is_solved_ok(G, g, sol), "puzzle %d: solve", id);
        CHECKF(is_sudoku_classic_unique(g), "puzzle %d: classic_unique", id);
    }
    CHECK(unique == PUZZLE_COUNT);
    CHECK(puzzle_collection_of(0) == 0 && puzzle_collection_of(PUZZLE_COUNT - 1) >= 0);
}

/* lines that cross: two diagonal steps (of one line or two) through the same 2x2 block, making an X */
static bool is_lines_crossing(const sudoku_geom_t *g)
{
    uint8_t blocks[81] = {0};
    for (int t = 0; t < g->nthermos; t++) {
        for (int i = 0; i + 1 < g->thermo_n[t]; i++) {
            int a = g->thermo_cell[t][i], b = g->thermo_cell[t][i + 1];
            if (a / 9 == b / 9 || a % 9 == b % 9) {
                continue;
            }
            int k = (a / 9 < b / 9 ? a / 9 : b / 9) * 9 + (a % 9 < b % 9 ? a % 9 : b % 9);
            if (blocks[k]) {
                return true;
            }
            blocks[k] = 1;
        }
    }
    return false;
}

/* every variant: a puzzle at Easy and Medium (and Hard where it's quick), one solution, its
 * level what the grader says, givens on the board; Kids 4x4 never above Medium */
static void test_generate(void)
{
    static sudoku_geom_t board;
    uint8_t g[81], sol[81];
    for (int v = 0; v < VAR_COUNT; v++) {
        int top = v == VAR_KIDS ? GEN_HARD : (v == VAR_CLASSIC || v == VAR_X || v == VAR_MINI || v == VAR_MINI8) ? GEN_HARD
                  : GEN_MEDIUM;
        for (int lv = GEN_EASY; lv <= top; lv++) {
            gen_level_t got;
            uint32_t seed = 1000u + (uint32_t)v * 17u + (uint32_t)lv;
            bool ok = sudoku_generate(v, (gen_level_t)lv, seed, g, &board, &got);
            CHECKF(ok, "%s %s: generated", variant_name(v), gen_level_name(lv));
            if (!ok) {
                continue;
            }
            CHECKF(board.variant == v, "%s: board variant %d", variant_name(v), board.variant);
            if (v == VAR_ZIPPER || v == VAR_BETWEEN || v == VAR_ENTROPIC || v == VAR_MODULAR || v == VAR_DUTCH ||
                    v == VAR_PARITY || v == VAR_KLINE || v == VAR_SLOW || v == VAR_NABNER || v == VAR_LOCKOUT || v == VAR_DARROW ||
                    v == VAR_TEN || v == VAR_PILL || v == VAR_AVG || v == VAR_SEQ || v == VAR_SAMEDIFF) {
                CHECKF(!is_lines_crossing(&board), "%s %s: two lines cross", variant_name(v), gen_level_name(lv));
            }
            CHECKF(is_givens_ok(&board, g), "%s %s: givens on the board", variant_name(v), gen_level_name(lv));
            CHECKF(sudoku_count_solutions(&board, g, 2) == 1, "%s %s: one solution", variant_name(v),
                   gen_level_name(lv));
            CHECKF(sudoku_solve(&board, g, sol) && is_solved_ok(&board, g, sol), "%s %s: solution valid",
                   variant_name(v), gen_level_name(lv));
            int graded = sudoku_grade(&board, g);
            CHECKF(graded == (int)got, "%s %s: graded %d, generator said %d", variant_name(v),
                   gen_level_name(lv), graded, (int)got);
            if (v == VAR_KIDS)
                CHECKF(got <= GEN_MEDIUM, "Kids 4x4 %s came out %s", gen_level_name(lv),
                       gen_level_name(got));
            if (v != VAR_KIDS && lv < GEN_HARD)
                CHECKF((int)got == lv, "%s %s came out %s", variant_name(v),
                       gen_level_name(lv), gen_level_name(got));
        }
    }
}

/* the same seed, the same puzzle (the daily puzzle is made from the date); golden hashes
 * pin today's generator: if one changes on purpose, every board's daily puzzles change too */
static void test_determinism(void)
{
    static const struct { int variant, level; uint32_t seed, hash; } GOLD[] = {
        {VAR_CLASSIC, GEN_EASY, 20261120u, 0x440f8c01u},     /* (pinned 2026-11-20: make -C tests golden) */
        {VAR_CLASSIC, GEN_HARD, 20261121u, 0x3c983ed9u},
        {VAR_MINI, GEN_EASY, 20261123u, 0xf339879au},
        {VAR_KILLER, GEN_EASY, 20261124u, 0xf22d9532u},
        {VAR_KIDS, GEN_EASY, 42u, 0x0576ce16u},
    };
    static sudoku_geom_t b1, b2;
    for (size_t i = 0; i < sizeof(GOLD) / sizeof(GOLD[0]); i++) {
        uint8_t g1[81], g2[81];
        gen_level_t l1, l2;
        sudoku_generate(GOLD[i].variant, (gen_level_t)GOLD[i].level, GOLD[i].seed, g1, &b1, &l1);
        sudoku_generate(GOLD[i].variant, (gen_level_t)GOLD[i].level, GOLD[i].seed, g2, &b2, &l2);
        CHECKF(!memcmp(g1, g2, 81) && l1 == l2 && is_same_layout(&b1, &b2), "%s seed %u: not the same twice",
               variant_name(GOLD[i].variant), GOLD[i].seed);
        uint8_t key[81 + 81 + 81];                  /* givens, regions, cages: the whole puzzle */
        memcpy(key, g1, 81);
        memcpy(key + 81, b1.region, 81);
        memcpy(key + 162, b1.cage_of, 81);
        uint32_t h = fnv1a(key, sizeof(key));
        if (getenv("PRINT_GOLDEN"))
            printf("    golden %s %s seed %u: 0x%08x\n", variant_name(GOLD[i].variant),
                   gen_level_name(GOLD[i].level), GOLD[i].seed, h);
        else
            CHECKF(h == GOLD[i].hash, "%s %s seed %u: 0x%08x, pinned 0x%08x", variant_name(GOLD[i].variant),
                   gen_level_name(GOLD[i].level), GOLD[i].seed, h, GOLD[i].hash);
    }
}

/* layouts as text and back (what sudoku.db keeps), and whole puzzles through an .sdx line
 * both ways (the export / import, and Send by sound with the givens packed) */
static void test_texts_and_sdx(void)
{
    static sudoku_geom_t board, back;
    static char cages[STATS_CAGES_LEN_T], marks[STATS_CAGES_LEN_T], thermos[STATS_CAGES_LEN_T], line[4096];
    char regions[82];
    for (int v = 0; v < VAR_COUNT; v++) {
        uint8_t g[81];
        gen_level_t got;
        if (!sudoku_generate(v, GEN_EASY, 777u + (uint32_t)v, g, &board, &got)) {
            continue;
        }
        layout_texts(&board, regions, cages, marks, thermos, (int)sizeof(cages));
        for (int pack = 0; pack <= 1; pack++) {
            int len = sdx_format(v, got, g, regions, cages, marks, thermos, pack, line, sizeof(line));
            CHECKF(len > 0, "%s: sdx_format", variant_name(v));
            if (len <= 0) {
                continue;
            }
            sdx_puzzle_t p;
            CHECKF(sdx_parse(line, &p), "%s: sdx_parse (packed %d)", variant_name(v), pack);
            CHECKF(p.variant == v && p.level == (int)got && !memcmp(p.givens, g, 81), "%s: fields back (packed %d)",
                   variant_name(v), pack);
            CHECKF(sdx_geom(&p, &back) && is_same_layout(&board, &back), "%s: layout back (packed %d)",
                   variant_name(v), pack);
            CHECKF(sudoku_count_solutions(&back, p.givens, 2) == 1, "%s: still one solution", variant_name(v));
        }
    }
}

/* Mathrax: the pairs each operation allows, its text read and written back (and refused when it isn't one);
 * Dutch Flatmates: the rule check marks a 5 with neither a 1 above nor a 9 below, and not one with either */
static void test_flatmates_mathrax(void)
{
    CHECK(is_sudoku_mathrax_pair_ok(MX_SUM, 9, 2, 7) && !is_sudoku_mathrax_pair_ok(MX_SUM, 9, 3, 7));
    CHECK(is_sudoku_mathrax_pair_ok(MX_DIFF, 2, 3, 5) && is_sudoku_mathrax_pair_ok(MX_DIFF, 2, 5, 3) &&
          !is_sudoku_mathrax_pair_ok(MX_DIFF, 2, 3, 4));
    CHECK(is_sudoku_mathrax_pair_ok(MX_PROD, 12, 3, 4) && is_sudoku_mathrax_pair_ok(MX_PROD, 12, 2, 6) &&
          !is_sudoku_mathrax_pair_ok(MX_PROD, 12, 2, 5));
    CHECK(is_sudoku_mathrax_pair_ok(MX_QUOT, 3, 2, 6) && is_sudoku_mathrax_pair_ok(MX_QUOT, 3, 9, 3) &&
          !is_sudoku_mathrax_pair_ok(MX_QUOT, 3, 2, 5));
    CHECK(is_sudoku_mathrax_pair_ok(MX_EVEN, 0, 2, 8) && !is_sudoku_mathrax_pair_ok(MX_EVEN, 0, 2, 7));
    CHECK(is_sudoku_mathrax_pair_ok(MX_ODD, 0, 1, 9) && !is_sudoku_mathrax_pair_ok(MX_ODD, 0, 1, 8));
    CHECK(sudoku_mathrax_partners(MX_SUM, 3, 1) == (1u << 2) && sudoku_mathrax_partners(MX_SUM, 3, 5) == 0);
    char lab[8];
    sudoku_mathrax_label(MX_PROD, 12, lab);
    CHECK(!strcmp(lab, "12\xc3\x97"));
    sudoku_mathrax_label(MX_ODD, 0, lab);
    CHECK(!strcmp(lab, "O"));

    static sudoku_geom_t b;
    char buf[256];
    CHECK(sudoku_geom_mathrax_text("10:9+;30:2-;40:12x;60:3/;12:E;70:O", &b) && b.variant == VAR_MATHRAX && b.nmx == 6);
    CHECK(b.mx_op[3] == MX_QUOT && b.mx_val[3] == 3 && b.mx_op[4] == MX_EVEN && b.mx_val[4] == 0);
    CHECK(b.mx_of[10][0] == 0 && b.mx_of[11][0] == 0 && b.mx_of[19][0] == 0 && b.mx_of[20][0] == 0 &&
          b.mx_of[28][0] == MX_NONE && b.mx_of[21][0] == 4);   /* (21: the E circle's, at 12) */
    CHECK(sudoku_mathrax_text(&b, buf, sizeof(buf)) && !strcmp(buf, "10:9+;30:2-;40:12x;60:3/;12:E;70:O"));
    static const char *const BAD[] = {"", "8:9+", "80:9+", "10:9", "10:9?", "10:1/", "10:0-", "10:3E", "10:9+;10:5+"};
    for (size_t k = 0; k < sizeof(BAD) / sizeof(BAD[0]); k++) {
        CHECKF(!sudoku_geom_mathrax_text(BAD[k], &b), "Mathrax text \"%s\" refused", BAD[k]);
    }
    CHECK(sudoku_geom(VAR_CLASSIC)->mx_of[40][0] == MX_NONE && sudoku_geom(VAR_FLATMATES)->nmx == 0);

    const sudoku_geom_t *F = sudoku_geom(VAR_FLATMATES);   /* the rule check */
    bool out[81];
    uint8_t v[81] = {0};
    v[40] = 5;                                      /* a lone 5: fine while its neighbours are empty */
    CHECK(game_conflicts(F, v, out) == 0);
    v[31] = 2;                                      /* no 1 above, but a 9 can still come below */
    CHECK(game_conflicts(F, v, out) == 0);
    v[49] = 7;                                      /* neither: the 5 and both neighbours marked */
    CHECK(game_conflicts(F, v, out) > 0 && out[40] && out[31] && out[49]);
    v[49] = 9;
    CHECK(game_conflicts(F, v, out) == 0);
    memset(v, 0, 81);
    v[4] = 5;                                       /* top row: only a 9 below will do */
    v[13] = 8;
    CHECK(game_conflicts(F, v, out) > 0 && out[4] && out[13]);
    CHECK(is_sudoku_fits(F, v, 13, 9) == false);    /* (13 is filled) */
    v[13] = 0;
    CHECK(sudoku_fits_why(F, v, 13, 8) == FIT_FLATMATES && is_sudoku_fits(F, v, 13, 9));
}

/* Point Symmetry: the centre is 5, a digit sets its mirror, the rule check marks a pair not making 10;
 * Before Nine: the line check exact on full lines and never wrong on partial ones, the clue worked out,
 * the text read back, the rule check */
static void test_psym_b9(void)
{
    const sudoku_geom_t *P = sudoku_geom(VAR_PSYM);
    uint8_t v[81] = {0};
    bool out[81];
    CHECK(P->psym && P->allow[40] == (1u << 5) && is_sudoku_geom_tinted(P, 40) && !is_sudoku_geom_tinted(P, 41));
    CHECK(sudoku_fits_why(P, v, 40, 4) == FIT_ALLOW && is_sudoku_fits(P, v, 40, 5));
    v[0] = 3;                                       /* r1c1 = 3: r9c9 is 7 */
    CHECK(is_sudoku_fits(P, v, 80, 7) && sudoku_fits_why(P, v, 80, 6) == FIT_PSYM);
    v[80] = 6;
    CHECK(game_conflicts(P, v, out) > 0 && out[0] && out[80]);
    v[80] = 7;
    CHECK(game_conflicts(P, v, out) == 0);

    static const struct { uint8_t x[9]; int c; bool ok; } L[] = {
        {{3, 5, 2, 9, 1, 4, 6, 7, 8}, 10, true},  {{3, 5, 2, 9, 1, 4, 6, 7, 8}, 11, false},
        {{9, 1, 2, 3, 4, 5, 6, 7, 8}, 1, false},  {{1, 2, 3, 4, 5, 6, 7, 8, 9}, 36, true},
        {{3, 0, 0, 0, 0, 0, 0, 0, 0}, 3, true},   /* (the 9 next) */
        {{3, 0, 0, 0, 0, 0, 0, 0, 0}, 2, false},  /* (already over) */
        {{3, 0, 9, 0, 0, 0, 0, 0, 0}, 4, true},   /* 3 + 1 */
        {{3, 0, 9, 0, 0, 0, 0, 0, 0}, 12, false}, /* 3 + 8 at most */
        {{3, 8, 0, 0, 0, 0, 0, 0, 0}, 4, false},  /* 3 + 8 is past it, the 9 can't be before the 8 */
        {{0, 0, 0, 0, 0, 0, 0, 0, 9}, 36, true},  {{0, 0, 0, 0, 0, 0, 0, 0, 9}, 35, false},
    };
    for (size_t k = 0; k < sizeof(L) / sizeof(L[0]); k++) {
        CHECKF(is_gen_b9_line_ok(L[k].x, L[k].c) == L[k].ok, "Before Nine line %zu: clue %d", k, L[k].c);
    }
    uint8_t full[81];
    for (int c = 0; c < 81; c++) {
        full[c] = (uint8_t)((c / 9 * 3 + c / 27 + c % 9) % 9 + 1);   /* (a valid grid, row 1: 1..9) */
    }
    CHECK(sudoku_b9_of(full, 0) == 36 && sudoku_b9_of(full, 9) == sudoku_b9_of(full, 9));
    full[5] = 0;
    CHECK(sudoku_b9_of(full, 0) == -1);

    static sudoku_geom_t b;
    char buf[96];
    CHECK(sudoku_geom_b9_text("10,0,0,0,0,0,0,0,0,36,0,0,0,0,0,0,0,0", &b) && b.b9 && b.b9_sum[0] == 10 &&
          b.b9_sum[9] == 36 && !(b.allow[0] >> 9 & 1));
    CHECK(sudoku_b9_text(&b, buf, sizeof(buf)) && !strcmp(buf, "10,0,0,0,0,0,0,0,0,36,0,0,0,0,0,0,0,0"));
    CHECK(!sudoku_geom_b9_text("37,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b));
    memset(v, 0, 81);
    v[0] = 3;
    v[1] = 5;
    v[2] = 9;                                       /* 3 + 5 = 8, not 10 */
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[1] && out[2]);
    v[2] = 2;
    v[3] = 9;
    CHECK(game_conflicts(&b, v, out) == 0);
}

/* Quadro: three of one parity in a 2x2 block leave the fourth the other, four turn red; Anti-Queen 9s: a 9 rules
 * 9 out along its diagonals, two 9s on one turn red, other digits may share one */
static void test_quadro_aq9(void)
{
    const sudoku_geom_t *Q = sudoku_geom(VAR_QUADRO), *A = sudoku_geom(VAR_AQ9);
    uint8_t v[81] = {0};
    bool out[81];
    v[0] = 1;
    v[1] = 3;
    v[9] = 5;                                       /* three odd: r2c2 is even */
    CHECK(sudoku_fits_why(Q, v, 10, 7) == FIT_QUADRO && is_sudoku_fits(Q, v, 10, 4));
    CHECK(game_conflicts(Q, v, out) == 0);
    v[10] = 7;
    CHECK(game_conflicts(Q, v, out) > 0 && out[0] && out[1] && out[9] && out[10]);
    v[10] = 4;
    CHECK(game_conflicts(Q, v, out) == 0);
    memset(v, 0, 81);
    v[40] = 9;                                      /* the centre: no 9 on either diagonal through it */
    CHECK(sudoku_fits_why(A, v, 0, 9) == FIT_AQ9 && sudoku_fits_why(A, v, 72, 9) == FIT_AQ9);
    CHECK(sudoku_fits_why(A, v, 30, 9) == FIT_UNIT);   /* (r4c4: its box has it) */
    CHECK(is_sudoku_fits(A, v, 1, 9) && is_sudoku_fits(A, v, 0, 8));
    v[0] = 8;
    v[80] = 8;                                      /* 8s may share a diagonal */
    CHECK(game_conflicts(A, v, out) == 0);
    v[8] = 9;                                       /* r1c9: on the other diagonal of the centre's 9 */
    CHECK(game_conflicts(A, v, out) > 0 && out[8] && out[40] && !out[0]);
}

/* Next to Nine: the line check exact on full lines and never wrong on partial ones, the clue worked out, the text
 * read back; Clone Sudoku: its text read back (and refused when it isn't pairs), a cell and its clone the same */
static void test_n9_clone(void)
{
    static const struct { uint8_t x[9]; int c; bool ok; } L[] = {   /* (clues: bit d - 1) */
        {{3, 5, 2, 9, 1, 4, 6, 7, 8}, (1 << 1) | (1 << 0), true}, {{3, 5, 2, 9, 1, 4, 6, 7, 8}, 1 << 1, false},
        {{9, 1, 2, 3, 4, 5, 6, 7, 8}, 1 << 0, true}, {{9, 1, 2, 3, 4, 5, 6, 7, 8}, (1 << 0) | (1 << 1), false},
        {{0, 0, 0, 0, 0, 0, 0, 0, 0}, 1 << 4, true},          /* (an end: the 9 first or last, a 5 beside it) */
        {{0, 0, 0, 0, 5, 0, 0, 0, 0}, 1 << 4, false},         /* (the 5 in the middle: never beside a 9 at an end) */
        {{0, 0, 9, 0, 0, 0, 0, 0, 0}, 1 << 4, false},         /* (a 9 in the middle, one digit wanted) */
        {{0, 7, 9, 0, 0, 0, 0, 0, 0}, (1 << 6) | (1 << 2), true}, {{0, 7, 9, 3, 0, 0, 0, 0, 0}, (1 << 6) | (1 << 2), true},
        {{0, 7, 9, 4, 0, 0, 0, 0, 0}, (1 << 6) | (1 << 2), false},
        {{3, 0, 9, 0, 0, 0, 0, 0, 0}, (1 << 6) | (1 << 2), false},   /* (its 3 elsewhere, not beside the 9) */
    };
    for (size_t k = 0; k < sizeof(L) / sizeof(L[0]); k++) {
        CHECKF(is_gen_n9_line_ok(L[k].x, L[k].c) == L[k].ok, "Next to Nine line %zu", k);
    }
    static sudoku_geom_t b;
    char buf[128];
    CHECK(sudoku_geom_n9_text("37,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,18", &b) && b.n9 && b.n9_set[0] == ((1 << 2) | (1 << 6)) &&
          b.n9_set[1] == (1 << 4) && !(b.allow[9 + 4] >> 9 & 1) && (b.allow[9] >> 9 & 1));
    CHECK(sudoku_n9_text(&b, buf, sizeof(buf)) && !strcmp(buf, "37,5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,18"));
    CHECK(!sudoku_geom_n9_text("379,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b) &&
          !sudoku_geom_n9_text("9,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0", &b));
    uint8_t full[81];
    for (int c = 0; c < 81; c++) {
        full[c] = (uint8_t)((c / 9 * 3 + c / 27 + c % 9) % 9 + 1);   /* (row 1: 1..9) */
    }
    CHECK(sudoku_n9_of(full, 0) == 1 << 7);         /* (row 1's 9 last, its 8 beside it) */

    CHECK(sudoku_geom_clone_text("0,1,10>3,4", &b) && b.variant == VAR_CLONE && b.nclone == 1 && b.clone_of[0] == 31 &&
          b.clone_of[31] == 0 && b.clone_of[10] == 41 && b.clone_pair[1] == 0 && b.clone_pair[2] == CLONE_NONE);
    CHECK(sudoku_clone_text(&b, buf, sizeof(buf)) && !strcmp(buf, "0,1,10>3,4"));
    static const char *const BAD[] = {"", "0,1>0,0", "0,1>0,3", "0,1>3,0", "0>1,1", "8>1,1", "0,1>1,1",
                                      "0>3,3;0>4,4", "0>3,3;30>3,3", "0>9,0"
                                     };
    for (size_t k = 0; k < sizeof(BAD) / sizeof(BAD[0]); k++) {
        CHECKF(!sudoku_geom_clone_text(BAD[k], &b), "Clone text \"%s\" refused", BAD[k]);
    }
    CHECK(sudoku_geom_clone_text("0,1,10>3,4", &b));
    uint8_t v[81] = {0};
    bool out[81];
    v[0] = 5;
    CHECK(sudoku_fits_why(&b, v, 31, 6) == FIT_CLONE && is_sudoku_fits(&b, v, 31, 5));
    v[31] = 6;
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[31]);
    v[31] = 5;
    CHECK(game_conflicts(&b, v, out) == 0);
}

/* Search Nine: its text read back (and refused when an arrow points off the board), an arrow's cell narrowed to the
 * distances on the board (never 9), the solver's rule and the conflicts, the grader's step */
static void test_s9(void)
{
    static sudoku_geom_t b;
    char t[82], buf[128];
    memset(t, '.', 81);
    t[81] = 0;
    t[0] = 'r';                                     /* r1c1, right: the 9 1..8 cells on */
    t[8 * 9 + 4] = 'u';                             /* r9c5, up */
    t[40] = 'l';                                    /* r5c5, left: 1..4 */
    CHECK(sudoku_geom_s9_text(t, &b) && b.variant == VAR_S9 && b.s9 && b.s9_dir[0] == S9_RIGHT &&
          b.s9_dir[76] == S9_UP && b.allow[0] == 0x1FE && b.allow[40] == 0x1E);
    CHECK(sudoku_s9_text(&b, buf, sizeof(buf)) && !strcmp(buf, t));
    t[8] = 'r';                                     /* r1c9 pointing right: off the board */
    CHECK(!sudoku_geom_s9_text(t, &b));
    t[8] = 'x';
    CHECK(!sudoku_geom_s9_text(t, &b) && !sudoku_geom_s9_text("u", &b));
    t[8] = '.';
    CHECK(sudoku_geom_s9_text(t, &b));
    CHECK(sudoku_s9_cell(0, S9_RIGHT, 8) == 8 && sudoku_s9_cell(0, S9_UP, 1) == -1 && sudoku_s9_cell(40, S9_DOWN, 4) == 76 &&
          sudoku_s9_cell(40, S9_NONE, 1) == -1);

    uint8_t v[81] = {0};
    bool out[81];
    v[0] = 3;                                       /* r1c1 = 3, right: r1c4 is the 9 */
    CHECK(sudoku_fits_why(&b, v, 1, 9) == FIT_S9 && is_sudoku_fits(&b, v, 3, 9) && sudoku_fits_why(&b, v, 3, 5) == FIT_S9);
    v[0] = 0;
    v[3] = 9;                                       /* the 9 at r1c4: r1c1 is 3 */
    CHECK(sudoku_fits_why(&b, v, 0, 2) == FIT_S9 && is_sudoku_fits(&b, v, 0, 3));
    v[3] = 0;
    CHECK(!is_sudoku_fits(&b, v, 0, 9) && !is_sudoku_fits(&b, v, 40, 5));   /* (an arrow's cell: never 9, never past the edge) */
    v[38] = 9;                                      /* r5c3: 2 left of r5c5 */
    CHECK(is_sudoku_fits(&b, v, 40, 2) && !is_sudoku_fits(&b, v, 40, 3));
    v[38] = 0;
    v[44] = 9;                                      /* r5c9: right of r5c5's arrow, which points left: no */
    CHECK(sudoku_fits_why(&b, v, 44, 9) == FIT_S9 || !is_sudoku_fits(&b, v, 44, 9));
    v[44] = 0;
    v[0] = 3;
    v[3] = 9;
    CHECK(game_conflicts(&b, v, out) == 0);
    v[3] = 5;
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[3]);
    v[3] = 0;
    v[5] = 9;                                       /* the row's 9 elsewhere */
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[5]);
    v[5] = 0;
    v[0] = 9;                                       /* a 9 in an arrow's cell */
    CHECK(game_conflicts(&b, v, out) > 0 && out[0]);

    for (int lv = GEN_EASY; lv <= GEN_EXPERT; lv++) {   /* made, one solution, the solution keeps every arrow */
        uint8_t g[81], sol[81];
        gen_level_t got;
        CHECKF(sudoku_generate(VAR_S9, (gen_level_t)lv, 99u + (uint32_t)lv, g, &b, &got), "Search Nine %s made",
               gen_level_name(lv));
        CHECK(b.s9 && sudoku_count_solutions(&b, g, 2) == 1 && sudoku_solve(&b, g, sol) && is_solved_ok(&b, g, sol));
        CHECK(game_conflicts(&b, sol, out) == 0);
    }
}

/* Battlefield: the clue worked out (a gap, an overlap, the two just meeting), the line check exact on full lines and
 * never wrong on partial ones, the text read back (and refused when it isn't one), the conflicts, made at each level */
static void test_bf(void)
{
    uint8_t full[81] = {0};
    /* X 3, Y 2: the gap 9 5 1 8 = 23; X 7, Y 5: the overlap, cells 4..6, 9 + 4 + 6 = 19; X 4, Y 5: they meet, 0 */
    static const uint8_t R[3][9] = {{3, 7, 4, 9, 5, 1, 8, 6, 2}, {7, 1, 2, 3, 9, 4, 6, 8, 5}, {4, 1, 2, 3, 6, 7, 8, 9, 5}};
    static const int SUM[3] = {23, 19, 0};
    for (int r = 0; r < 3; r++) {
        memcpy(full + r * 9, R[r], 9);
        CHECKF(sudoku_bf_of(full, r) == SUM[r], "Battlefield row %d: %d", r, sudoku_bf_of(full, r));
        CHECKF(is_gen_bf_line_ok(R[r], SUM[r] + 1) && !is_gen_bf_line_ok(R[r], SUM[r] + 2), "Battlefield line %d", r);
    }
    CHECK(sudoku_bf_of(full, 9) == -1);             /* (column 1: not filled) */
    uint32_t rng = 5;                               /* partial lines of full ones: never ruled out */
    for (int t = 0; t < 2000; t++) {
        uint8_t x[9], part[9];
        for (int k = 0; k < 9; k++) {
            x[k] = (uint8_t)(k + 1);
        }
        for (int k = 8; k > 0; k--) {
            rng = rng * 1103515245u + 12345u;
            const int j = (int)(rng >> 16) % (k + 1);
            const uint8_t y = x[k];
            x[k] = x[j];
            x[j] = y;
        }
        uint8_t line[81] = {0};
        memcpy(line, x, 9);
        const int c = sudoku_bf_of(line, 0) + 1;
        for (int k = 0; k < 9; k++) {
            rng = rng * 1103515245u + 12345u;
            part[k] = (rng >> 16) % 3 ? x[k] : 0;
        }
        CHECKF(is_gen_bf_line_ok(part, c), "Battlefield partial line %d", t);
    }
    static sudoku_geom_t b;
    char buf[128];
    CHECK(sudoku_geom_bf_text("23,.,0,.,.,.,.,.,.,.,.,.,.,.,.,.,.,45", &b) && b.variant == VAR_BF && b.bf &&
          b.bf_clue[0] == 24 && b.bf_clue[1] == 0 && b.bf_clue[2] == 1 && b.bf_clue[17] == 46);
    CHECK(sudoku_bf_text(&b, buf, sizeof(buf)) && !strcmp(buf, "23,.,0,.,.,.,.,.,.,.,.,.,.,.,.,.,.,45"));
    CHECK(!sudoku_geom_bf_text("46,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.", &b) &&
          !sudoku_geom_bf_text("-1,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.", &b) && !sudoku_geom_bf_text("1,2", &b) &&
          !sudoku_geom_bf_text("", &b));
    CHECK(sudoku_geom_bf_text("23,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.,.", &b));
    uint8_t v[81] = {0};
    bool out[81];
    memcpy(v, R[0], 9);
    CHECK(game_conflicts(&b, v, out) == 0);
    v[3] = 0;                                       /* (a cell of the gap empty: not judged yet) */
    CHECK(game_conflicts(&b, v, out) == 0);
    memset(v, 0, 9);                                /* r1c1 = 9 and r1c9 = 8: the first 9 cells, overlapping the */
    v[8] = 8;                                       /* last 8 (r1c2..r1c9): 45 - 9 at least 36, never 23 */
    CHECK(sudoku_fits_why(&b, v, 0, 9) == FIT_BF_ROW);
    memcpy(v, R[2], 9);                             /* (row 1 with a gap of 0: not 23) */
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[8]);

    for (int lv = GEN_EASY; lv <= GEN_EXPERT; lv++) {   /* made, one solution, the solution keeps every clue */
        uint8_t g[81], sol[81];
        gen_level_t got;
        CHECKF(sudoku_generate(VAR_BF, (gen_level_t)lv, 31u + (uint32_t)lv, g, &b, &got), "Battlefield %s made",
               gen_level_name(lv));
        CHECK(b.bf && sudoku_count_solutions(&b, g, 2) == 1 && sudoku_solve(&b, g, sol) && is_solved_ok(&b, g, sol));
        CHECK(game_conflicts(&b, sol, out) == 0);
    }
}

/* Sequence Lines: what a cell may hold by its line (one step all along, never 0), the conflicts */
static void test_seq(void)
{
    static sudoku_geom_t b;
    CHECK(sudoku_geom_lines_text(VAR_SEQ, "0,1,2,3;20,30,40", &b) && b.line_kind == LINE_SEQ && b.nthermos == 2);
    uint8_t v[81] = {0};
    bool out[81];
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == 0x1FC);   /* (empty: 2..8; a cell with one on each side is never 1 or 9) */
    v[0] = 2;
    v[3] = 8;                                       /* 2 _ _ 8: a step of 2 */
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == 1u << 4 && gen_line_allow(&b, 0, 2, v, NULL) == 1u << 6);
    v[3] = 3;                                       /* 2 _ _ 3: no whole step */
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == 0);
    v[3] = 0;
    v[0] = 9;                                       /* 9 first: down by 1 or 2 (four cells stay in 1..9) */
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == ((1u << 8) | (1u << 7)));
    v[0] = 0;
    v[30] = 5;                                      /* the middle of three: anything but 5, steps up to 4 either way */
    CHECK(gen_line_allow(&b, 1, 0, v, NULL) == (0x3FE & ~(1u << 5)));
    CHECK(sudoku_fits_why(&b, v, 20, 5) != FIT_OK);
    v[20] = 3;
    v[40] = 7;
    CHECK(game_conflicts(&b, v, out) == 0);
    v[40] = 6;
    CHECK(game_conflicts(&b, v, out) > 0 && out[20] && out[30] && out[40]);
    v[40] = 0;
    v[20] = 5;                                      /* (a step of 0: also in a column, a repeat; the line says so too) */
    CHECK(game_conflicts(&b, v, out) > 0 && out[20] && out[30]);
}

/* Same Difference Lines: what a line leaves a cell (one distance all along), the conflicts; Product Dots: the text
 * read back (a product no two different digits make refused), what a dot leaves its neighbour, the conflicts;
 * Miracle: Chess Sudoku's peers and Non-Consecutive's rule together */
static void test_samediff_pdot(void)
{
    static sudoku_geom_t b;
    CHECK(sudoku_geom_lines_text(VAR_SAMEDIFF, "0,1,2,3;20,30,40", &b) && b.line_kind == LINE_SAMEDIFF);
    uint8_t v[81] = {0};
    bool out[81];
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == 0x3FE);
    v[0] = 2;
    v[2] = 8;                                       /* 2 _ 8: 3 apart, 5 between and 5 after */
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == 1u << 5 && gen_line_allow(&b, 0, 3, v, NULL) == 1u << 5);
    v[2] = 7;                                       /* 2 _ 7: nothing the same distance from both */
    CHECK(gen_line_allow(&b, 0, 1, v, NULL) == 0);
    memset(v, 0, sizeof(v));
    v[20] = 3;
    v[30] = 5;
    v[40] = 3;                                      /* down and back up: 2 apart each time */
    CHECK(game_conflicts(&b, v, out) == 0);
    v[40] = 6;
    CHECK(game_conflicts(&b, v, out) > 0 && out[20] && out[30] && out[40]);

    char buf[64];
    CHECK(sudoku_geom_prod_text("0:r:12;9:d:7", &b) && b.edge_kind == EDGE_PROD && EDGE_RIGHT(b.edge[0]) == 12 &&
          EDGE_DOWN(b.edge[9]) == 7);
    CHECK(sudoku_diff_text(&b, buf, sizeof(buf)) && !strcmp(buf, "0:r:12;9:d:7"));
    CHECK(!sudoku_geom_prod_text("0:r:11", &b) && !sudoku_geom_prod_text("0:r:25", &b) &&
          !sudoku_geom_prod_text("8:r:12", &b) && !sudoku_geom_prod_text("0:r:81", &b));
    CHECK(sudoku_geom_prod_text("0:r:12;9:d:7", &b));
    memset(v, 0, sizeof(v));
    v[0] = 3;                                       /* 3 x 4 = 12 */
    CHECK(gen_edge_allow(&b, 1, v, NULL) == 1u << 4 && sudoku_fits_why(&b, v, 1, 5) == FIT_EDGE);
    CHECK(gen_edge_allow(&b, 2, v, NULL) == 0x3FE);   /* (no dot: nothing said) */
    v[9] = 1;
    CHECK(gen_edge_allow(&b, 18, v, NULL) == 1u << 7);
    v[1] = 4;
    v[18] = 7;
    CHECK(game_conflicts(&b, v, out) == 0);
    v[1] = 5;
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[1]);

    const sudoku_geom_t *m = sudoku_geom(VAR_MIRACLE);
    memset(v, 0, sizeof(v));
    v[40] = 5;
    CHECK(sudoku_fits_why(m, v, 41, 4) == FIT_CONSEC && sudoku_fits_why(m, v, 51, 5) == FIT_XPEER &&
          sudoku_fits_why(m, v, 23, 5) == FIT_XPEER && is_sudoku_fits(m, v, 41, 7));
}

/* Anti-XV: what a neighbour leaves a cell (no sum of 5 or 10), the conflicts, a fixed board with no marks to keep;
 * Jigsaw X: a region map with both diagonals as units, read back from its text; Ratio Dots: the text read back (a
 * ratio outside 2-9 refused), what a dot leaves its neighbour (no dot: nothing), the conflicts */
static void test_antixv_jigx_ratio(void)
{
    const sudoku_geom_t *ax = sudoku_geom(VAR_ANTIXV);
    uint8_t v[81] = {0};
    bool out[81];
    CHECK(ax->edge_kind == EDGE_XV && ax->variant == VAR_ANTIXV && strcmp(variant_name(VAR_ANTIXV), "Anti-XV") == 0);
    v[40] = 1;                                      /* a 1: no 4 or 9 beside it */
    CHECK(gen_edge_allow(ax, 41, v, NULL) == (0x3FE & ~(1u << 4) & ~(1u << 9)));
    CHECK(sudoku_fits_why(ax, v, 31, 4) == FIT_EDGE && is_sudoku_fits(ax, v, 50, 7));
    v[41] = 9;
    CHECK(game_conflicts(ax, v, out) > 0 && out[40] && out[41]);
    v[41] = 7;
    CHECK(game_conflicts(ax, v, out) == 0);
    char regions[82], cages[64], marks[82], thermos[64];
    sudoku_layout_texts(ax, cages, sizeof(cages), marks, thermos, sizeof(thermos));
    CHECK(!cages[0] && !marks[0] && !thermos[0]);   /* (nothing beyond the givens) */
    CHECK(canon_digits(VAR_ANTIXV) == CANON_ASIS && canon_symmetries(VAR_ANTIXV) == 0xFF);

    static sudoku_geom_t b;
    uint8_t map[81];
    for (int c = 0; c < 81; c++) {
        map[c] = (uint8_t)(c / 27 * 3 + c % 9 / 3);  /* (the boxes: X-Sudoku as a Jigsaw X) */
    }
    CHECK(sudoku_geom_jigsaw_of(VAR_JIGX, map, &b) && b.variant == VAR_JIGX && b.diag && is_jigsaw_variant(VAR_JIGX));
    CHECK(b.npeers[40] == sudoku_geom(VAR_X)->npeers[40] && is_sudoku_geom_on_diag(&b, 80) &&
          !is_sudoku_geom_on_diag(&b, 1));
    for (int c = 0; c < 81; c++) {
        regions[c] = (char)('0' + map[c]);
    }
    regions[81] = 0;
    sdx_puzzle_t p = {.variant = VAR_JIGX, .regions = regions, .cages = "", .marks = "", .thermos = ""};
    static sudoku_geom_t back;
    CHECK(sdx_geom(&p, &back) && back.variant == VAR_JIGX && back.diag);

    char buf[64];
    CHECK(sudoku_geom_ratio_text("0:r:2;9:d:7", &b) && b.edge_kind == EDGE_RATIO && EDGE_RIGHT(b.edge[0]) == 2 &&
          EDGE_DOWN(b.edge[9]) == 7);
    CHECK(sudoku_diff_text(&b, buf, sizeof(buf)) && !strcmp(buf, "0:r:2;9:d:7"));
    CHECK(!sudoku_geom_ratio_text("0:r:1", &b) && !sudoku_geom_ratio_text("0:r:10", &b) &&
          !sudoku_geom_ratio_text("8:r:2", &b));
    CHECK(sudoku_geom_ratio_text("0:r:2;9:d:7", &b));
    memset(v, 0, sizeof(v));
    v[0] = 3;                                       /* 3 and 6 (2 x 3); 1.5 isn't a digit */
    CHECK(gen_edge_allow(&b, 1, v, NULL) == 1u << 6 && sudoku_fits_why(&b, v, 1, 5) == FIT_EDGE);
    CHECK(gen_edge_allow(&b, 2, v, NULL) == 0x3FE);   /* (no dot: nothing said) */
    v[9] = 7;
    CHECK(gen_edge_allow(&b, 18, v, NULL) == 1u << 1);
    v[1] = 6;
    v[18] = 1;
    CHECK(game_conflicts(&b, v, out) == 0);
    v[1] = 4;
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[1]);
}

/* Battenburg: its text read back (and refused with a mark on the last row or column), what a marked and an unmarked
 * block leave a cell, the conflicts */
static void test_batten(void)
{
    static sudoku_geom_t b;
    char t[82], buf[100];
    memset(t, '.', 81);
    t[81] = 0;
    t[0] = 'b';                                     /* the block r1c1-r2c2 is checkered; the one right of it isn't */
    CHECK(sudoku_geom_batten_text(t, &b) && b.batten && b.bat[0] == 1 && b.bat[1] == 0);
    CHECK(sudoku_batten_text(&b, buf, sizeof(buf)) && !strcmp(buf, t));
    t[8] = 'b';
    CHECK(!sudoku_geom_batten_text(t, &b));
    t[8] = '.';
    t[75] = 'b';
    CHECK(!sudoku_geom_batten_text(t, &b));
    t[75] = 'x';
    CHECK(!sudoku_geom_batten_text(t, &b));
    t[75] = '.';
    CHECK(sudoku_geom_batten_text(t, &b));
    uint8_t v[81] = {0};
    bool out[81];
    v[0] = 2;                                       /* marked: r2c2 even like r1c1, r1c2 and r2c1 odd */
    CHECK(sudoku_fits_why(&b, v, 10, 3) == FIT_BATTEN && is_sudoku_fits(&b, v, 10, 4));
    CHECK(sudoku_fits_why(&b, v, 1, 4) == FIT_BATTEN && is_sudoku_fits(&b, v, 1, 7));
    v[1] = 7;                                       /* unmarked block r1c2-r2c3: 7 / 5 . with 8 across: 3 odd not */
    v[10] = 4;                                      /* (r2c2 = 4 even) */
    v[2] = 6;                                       /* r1c3 even, r2c2 even, r1c2 odd: a checker needs r2c3 odd */
    CHECK(sudoku_fits_why(&b, v, 11, 5) == FIT_BATTEN && is_sudoku_fits(&b, v, 11, 8));
    v[9] = 5;                                       /* the marked block whole: 2 7 / 5 4 */
    v[11] = 0;
    CHECK(game_conflicts(&b, v, out) == 0);
    v[9] = 6;                                       /* 2 7 / 6 4: no checkerboard under a mark */
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[9]);
    v[9] = 5;
    v[11] = 1;                                      /* 7 6 / 4 1: a checkerboard without a mark */
    CHECK(game_conflicts(&b, v, out) > 0 && out[1] && out[2] && out[10] && out[11]);
}

/* Doublers: its text read back (and refused when the sums can't be), the doublers of a solution (one per row, column
 * and box, nine digits), a full cage short of its sum by a doubler (and by one that can't be), the logic never ruling
 * out the solution's digits or doublers, the cage hints (naming the doublers known), the canonical hash under turns */
static void test_doublers(void)
{
    static sudoku_geom_t b, back;
    CHECK(strcmp(variant_name(VAR_DOUBLER), "Doublers") == 0);
    CHECK(!sudoku_geom_doubler_text("2:0,1;3:2", &b));        /* (two different digits make 3 at least) */
    CHECK(sudoku_geom_doubler_text("4:0,1;3:2", &b) && b.doublers && b.variant == VAR_DOUBLER && b.ncages == 2 &&
          b.cage_sum[0] == 4);
    CHECK(!sudoku_geom_doubler_text("19:0", &b));             /* (9 twice is the most a cell makes) */
    uint8_t g[81], sol[81], dbl[81];
    gen_level_t got;
    int hint_kinds = 0;
    for (uint32_t seed = 1; seed <= 12; seed++) {
        const gen_level_t lv = (gen_level_t)(seed % 4);
        CHECKF(sudoku_generate(VAR_DOUBLER, lv, 900u + seed, g, &b, &got), "Doublers seed %u: made", seed);
        int total = 0;
        for (int k = 0; k < b.ncages; k++) {
            total += b.cage_sum[k];
        }
        CHECKF(total == 450, "Doublers seed %u: the sums add up to 450 (%d)", seed, total);
        char text[1024];
        CHECK(sudoku_cages_text(&b, text, sizeof(text)) && sudoku_geom_doubler_text(text, &back) &&
              is_same_layout(&b, &back));
        CHECK(sudoku_solve(&b, g, sol) && sudoku_doublers(&b, sol, dbl));
        unsigned rows = 0, cols = 0, boxes = 0, digits = 0;
        int n = 0;
        for (int c = 0; c < 81; c++) {
            if (dbl[c]) {
                n++;
                rows |= 1u << (c / 9);
                cols |= 1u << (c % 9);
                boxes |= 1u << b.region[c];
                digits |= 1u << sol[c];
            }
        }
        CHECKF(n == 9 && rows == 0x1FF && cols == 0x1FF && boxes == 0x1FF && digits == 0x3FE,
               "Doublers seed %u: nine doublers, one per row, column and box, nine digits", seed);
        bool out[81];
        CHECKF(game_conflicts(&b, sol, out) == 0, "Doublers seed %u: the solution breaks no rule", seed);
        uint8_t v[81];                              /* a doubler's cage, its doubler and a plain cell swapped */
        memcpy(v, sol, 81);
        for (int c = 0; c < 81; c++) {
            if (!dbl[c]) {
                continue;
            }
            const int k = b.cage_of[c];
            int o = -1;
            for (int i = 0; i < b.cage_n[k] && o < 0; i++) {
                const int x = b.cage_cell[k][i];
                o = x != c && !dbl[x] && sol[x] != sol[c] ? x : -1;
            }
            if (o >= 0) {                           /* the same digits, the doubled one elsewhere: the sum's off */
                v[c] = sol[o];
                v[o] = sol[c];
                CHECKF(game_conflicts(&b, v, out) > 0 && out[c] && out[o], "Doublers seed %u: a cage made wrong is "
                       "marked", seed);
                break;
            }
        }
        static logic_t L;                           /* the logic: never the solution's digits or doublers out */
        gen_logic_load(&L, &b, g);
        bool sound = true;
        for (int step = 0; step < 3000 && L.empty && !L.broken && sound; step++) {
            if (!gen_singles(&L) && !gen_dbl_logic(&L) && !gen_locked_candidates(&L) && !gen_pairs(&L)) {
                break;
            }
            for (int c = 0; c < 81 && sound; c++) {
                sound = (L.v[c] ? L.v[c] == sol[c] : (L.cand[c] >> sol[c] & 1) != 0) &&
                        (L.dbl[c] == LDBL_OPEN || (L.dbl[c] == LDBL_YES) == (dbl[c] != 0));
            }
        }
        CHECKF(sound && !L.broken, "Doublers seed %u: the logic keeps the solution", seed);
        CHECKF(lv == GEN_EXPERT || got == GEN_EXPERT || L.empty == 0, "Doublers seed %u: the logic solves a %s (%d left, broken %d)",
               seed, gen_level_name(got), L.empty, L.broken);
        sudoku_step_t st;                           /* the hints: a step, with its words */
        memcpy(v, g, 81);
        for (int k = 0; k < 40 && sudoku_next_step(&b, v, sol, &st) && st.cell >= 0; k++) {
            if (st.tech.kind == TECH_CAGE) {
                char words[600];
                uint8_t mark[81];
                hint_explain(&b, &st, 2, false, words, sizeof(words), mark);
                CHECKF(strstr(words, "a doubler counted twice") != NULL, "Doublers seed %u: hint words", seed);
                hint_kinds |= strstr(words, "its doubler") ? 1 : 2;   /* (a cage with a known doubler, or not) */
            }
            v[st.cell] = sol[st.cell];
        }
        const uint64_t h = canon_hash_geom(&b, g);  /* turned with its cages: the same puzzle */
        uint8_t cage_of[81], tr[81];
        for (int t = 1; t < 8; t++) {
            for (int c = 0; c < 81; c++) {
                tr[c] = g[canon_cell(t, 9, c)];
                cage_of[c] = b.cage_of[canon_cell(t, 9, c)];
            }
            uint8_t remap[CAGES_MAX], sums[CAGES_MAX], m = 0;     /* (cages renumbered in reading order) */
            memset(remap, CAGE_NONE, sizeof(remap));
            for (int c = 0; c < 81; c++) {
                if (remap[cage_of[c]] == CAGE_NONE) {
                    sums[m] = b.cage_sum[cage_of[c]];
                    remap[cage_of[c]] = m++;
                }
                cage_of[c] = remap[cage_of[c]];
            }
            CHECK(gen_geom_doubler(cage_of, sums, m, &back) && canon_hash_geom(&back, tr) == h);
        }
    }
    CHECKF(hint_kinds == 3, "Doublers: cage hints with a known doubler and without (%d)", hint_kinds);
}

/* Percent Sudoku: its units (the anti-diagonal, the two windows), tint and hint words; Clockface: the rule on four
 * cells, its text read back (and refused off the corners), what a circle leaves a cell, the conflicts, the hash's
 * mirror */
static void test_percent_clock(void)
{
    const sudoku_geom_t *p = sudoku_geom(VAR_PERCENT);
    CHECK(p->variant == VAR_PERCENT && p->percent && !p->diag && !p->windows &&
          strcmp(variant_name(VAR_PERCENT), "Percent Sudoku") == 0);
    CHECK(sudoku_geom_window(p, 10) == 0 && sudoku_geom_window(p, 70) == 3 && sudoku_geom_window(p, 16) == -1 &&
          sudoku_geom_window(p, 64) == -1);         /* (Hyper's top-right and bottom-left windows: not here) */
    CHECK(is_sudoku_geom_on_diag(p, 8) && is_sudoku_geom_on_diag(p, 72) && is_sudoku_geom_on_diag(p, 40) &&
          !is_sudoku_geom_on_diag(p, 0) && !is_sudoku_geom_on_diag(p, 80));
    CHECK(p->npeers[8] == 20 + 6 && p->npeers[10] == 20 + 3);   /* r1c9: the diagonal; r2c2: its window */
    CHECK(canon_symmetries(VAR_PERCENT) == 0xC5);
    uint8_t v[81] = {0};
    bool out[81];
    v[8] = 4;                                       /* r1c9 and r9c1: both on the diagonal */
    CHECK(sudoku_fits_why(p, v, 72, 4) != FIT_OK && is_sudoku_fits(p, v, 72, 5));
    v[72] = 4;
    CHECK(game_conflicts(p, v, out) > 0 && out[8] && out[72]);

    int q[4] = {1, 4, 6, 8};                        /* clockwise from the top-left */
    CHECK(is_sudoku_clock_ok(q, CLOCK_CW) && !is_sudoku_clock_ok(q, CLOCK_CCW));
    q[0] = 7;                                       /* 7 4 6 8: round from 4 (4 6 7 8 starting at the left) */
    CHECK(!is_sudoku_clock_ok(q, CLOCK_CW) && !is_sudoku_clock_ok(q, CLOCK_CCW));
    q[0] = 9;                                       /* 9 4 6 8: 4 6 8 9 clockwise from the top-right */
    CHECK(is_sudoku_clock_ok(q, CLOCK_CW));
    const int part[4] = {5, 0, 3, 0}, same[4] = {5, 0, 5, 0};
    CHECK(is_sudoku_clock_ok(part, CLOCK_CW) && is_sudoku_clock_ok(part, CLOCK_CCW) &&
          !is_sudoku_clock_ok(same, CLOCK_CW));

    static sudoku_geom_t b;
    char t[82], buf[100];
    memset(t, '.', 81);
    t[81] = 0;
    t[0] = 'w';                                     /* r1c1-r2c2 white, r1c3-r2c4 black */
    t[2] = 'b';
    CHECK(sudoku_geom_clock_text(t, &b) && b.clockface && b.variant == VAR_CLOCK && b.clk[0] == CLOCK_CW &&
          b.clk[2] == CLOCK_CCW && b.clk[1] == CLOCK_NONE);
    CHECK(sudoku_clock_text(&b, buf, sizeof(buf)) && !strcmp(buf, t));
    t[8] = 'w';
    CHECK(!sudoku_geom_clock_text(t, &b));
    t[8] = '.';
    t[75] = 'b';
    CHECK(!sudoku_geom_clock_text(t, &b));
    t[75] = 'x';
    CHECK(!sudoku_geom_clock_text(t, &b));
    t[75] = '.';
    CHECK(sudoku_geom_clock_text(t, &b));
    memset(v, 0, sizeof(v));
    v[0] = 9;                                       /* white, 9 top-left: the largest, so the top-right is the smallest */
    v[10] = 2;                                      /* ... and the bottom-right between them going round: 9 x 2 y */
    CHECK(sudoku_fits_why(&b, v, 1, 3) == FIT_CLOCK && is_sudoku_fits(&b, v, 1, 1));
    CHECK(sudoku_fits_why(&b, v, 9, 1) == FIT_CLOCK && is_sudoku_fits(&b, v, 9, 5));
    v[1] = 1;
    v[9] = 5;                                       /* 9 1 2 5: up from 1 clockwise */
    CHECK(game_conflicts(&b, v, out) == 0);
    v[9] = 0;
    v[1] = 3;                                       /* 9 3 2: down twice */
    CHECK(game_conflicts(&b, v, out) > 0 && out[0] && out[1] && out[10]);

    char cages[64], marks[82], thermos[64];
    v[1] = 0;
    sudoku_layout_texts(&b, cages, sizeof(cages), marks, thermos, sizeof(thermos));
    CHECK(!strcmp(marks, t));
    sdx_puzzle_t sp = {.variant = VAR_CLOCK, .regions = "", .cages = "", .marks = marks, .thermos = ""};
    static sudoku_geom_t back;
    CHECK(sdx_geom(&sp, &back) && back.clockface && back.clk[0] == CLOCK_CW && back.clk[2] == CLOCK_CCW);
    CHECK(canon_digits(VAR_CLOCK) == CANON_ASIS && canon_symmetries(VAR_CLOCK) == 0xFF && is_canon_layout(VAR_CLOCK));
    uint8_t giv[81] = {0};
    giv[40] = 5;
    static sudoku_geom_t m;                         /* mirrored left to right: white turns black: the same puzzle */
    m = b;
    memset(m.clk, 0, 81);
    m.clk[7] = CLOCK_CCW;                           /* (r1c1-r2c2 to r1c8-r2c9) */
    m.clk[5] = CLOCK_CW;
    CHECK(canon_hash_geom(&b, giv) == canon_hash_geom(&m, giv));
    m.clk[7] = CLOCK_CW;                            /* (not mirrored: another) */
    m.clk[5] = CLOCK_CCW;
    CHECK(canon_hash_geom(&b, giv) != canon_hash_geom(&m, giv));
}

/* Jigsaw 7x7: its map read (seven regions of seven on the 7x7, the cells off it ignored) and refused when it isn't
 * one; Jigsaw 6x6, 7x7, 8x8: made maps are connected and not line-like */
static void test_jig7(void)
{
    static sudoku_geom_t b;
    static const char *const M = "aaabbbb" "aaccbbb" "acccddd" "aeccddd" "eeeffdg" "eefffgg" "effgggg";
    uint8_t map[81] = {0};
    for (int i = 0; i < 49; i++) {
        map[i / 7 * 9 + i % 7] = (uint8_t)(M[i] - 'a');
    }
    map[8] = 5;                                     /* (off the board: ignored) */
    CHECK(sudoku_geom_jigsaw7(map, &b) && b.variant == VAR_JIG7 && b.n == 7 && b.ncells == 49 && b.nunits == 21 &&
          !b.used[7] && b.used[60] && b.region[60] == 6);
    CHECK(sudoku_geom_jigsaw_of(VAR_JIG7, map, &b) && !sudoku_geom_jigsaw_of(VAR_CLASSIC, map, &b));
    CHECK(!sudoku_geom_jigsaw_of(VAR_JIG6, map, &b) && !sudoku_geom_jigsaw_of(VAR_JIG8, map, &b));
    map[0] = 1;                                     /* (region a six cells, b eight) */
    CHECK(!sudoku_geom_jigsaw7(map, &b));
    map[0] = 7;
    CHECK(!sudoku_geom_jigsaw7(map, &b));
    CHECK(!sudoku_geom_jigsaw_n(5, map, &b) && !sudoku_geom_jigsaw_n(9, map, &b));
    static const uint8_t SIDES[] = {6, 7, 8};
    for (size_t s = 0; s < sizeof(SIDES); s++) {
        const int n = SIDES[s];
        uint32_t rng = 3;
        for (int k = 0; k < 50; k++) {              /* made maps: n connected regions of n */
            gen_jigsaw_n_map(n, map, &rng);
            CHECK(sudoku_geom_jigsaw_n(n, map, &b) && b.n == n && b.ncells == n * n && b.nunits == 3 * n &&
                  b.variant == (n == 6 ? VAR_JIG6 : n == 7 ? VAR_JIG7 : VAR_JIG8));
            for (int reg = 0; reg < n; reg++) {
                int cells[8], cnt = 0, seen = 1;
                for (int c = 0; c < 81; c++) {
                    if (b.used[c] && map[c] == reg && cnt < 8) {
                        cells[cnt++] = c;
                    }
                }
                unsigned in = 1;                    /* (grown from the first cell, side by side) */
                for (int round = 0; round < n; round++) {
                    for (int i = 0; i < cnt; i++) {
                        for (int j = 0; j < cnt && !(in >> i & 1); j++) {
                            const int d = abs(cells[i] - cells[j]);
                            if ((in >> j & 1) && (d == 9 || (d == 1 && cells[i] / 9 == cells[j] / 9))) {
                                in |= 1u << i;
                                seen++;
                            }
                        }
                    }
                }
                CHECKF(cnt == n && seen == n, "Jigsaw %dx%d map %d region %d in one piece", n, n, k, reg);
                int most = 0;                       /* (and not a row or a column, nearly) */
                for (int i = 0; i < n; i++) {
                    int row = 0, col = 0;
                    for (int j = 0; j < n; j++) {
                        row += b.used[i * 9 + j] && map[i * 9 + j] == reg;
                        col += b.used[j * 9 + i] && map[j * 9 + i] == reg;
                    }
                    most = row > most ? row : most;
                    most = col > most ? col : most;
                }
                CHECKF(most <= n - 2, "Jigsaw %dx%d map %d region %d: %d in one line", n, n, k, reg, most);
            }
        }
    }
}

/* Calcudoku Killer: its text read and written back, bad texts refused, a - or / cage only on two cells; a pair that
 * doesn't make its cage's number is a conflict; made puzzles use every operation */
static void test_calc(void)
{
    static sudoku_geom_t b;
    char buf[256];
    CHECK(sudoku_geom_calc_text("3+:0,1;12x:2,3,4;4-:9,10;3/:11,12", &b) && b.variant == VAR_CALC && b.ncages == 4);
    CHECK(b.cage_op[0] == MX_SUM && b.cage_sum[0] == 3 && b.cage_op[1] == MX_PROD && b.cage_prod[1] == 12 &&
          b.cage_op[2] == MX_DIFF && b.cage_dq[2] == 4 && b.cage_op[3] == MX_QUOT && b.cage_dq[3] == 3);
    CHECK(sudoku_cages_text(&b, buf, sizeof(buf)) && !strcmp(buf, "3+:0,1;12x:2,3,4;4-:9,10;3/:11,12"));
    CHECK(!sudoku_geom_calc_text("3:0,1", &b));     /* (no operation) */
    CHECK(!sudoku_geom_calc_text("3E:0,1", &b));    /* (not one of + - x /) */
    CHECK(!sudoku_geom_calc_text("4-:0,1,2", &b));  /* (- and /: two cells) */
    CHECK(!sudoku_geom_calc_text("1/:0,1", &b));    /* (a quotient of 1: the same digit twice) */
    CHECK(!sudoku_geom_calc_text("9-:0,1", &b));    /* (no two digits 9 apart) */
    CHECK(!sudoku_geom_calc_text("2+:0,1", &b));    /* (two different digits: 3 or more) */
    CHECK(!sudoku_geom_killer_text("3+:0,1", &b) && !sudoku_geom_product_text("3x:0,1", &b));
    CHECK(is_calc_pair(MX_DIFF, 4, 2, 6) && is_calc_pair(MX_DIFF, 4, 6, 2) && !is_calc_pair(MX_DIFF, 4, 2, 5));
    CHECK(is_calc_pair(MX_QUOT, 3, 2, 6) && is_calc_pair(MX_QUOT, 3, 9, 3) && !is_calc_pair(MX_QUOT, 3, 2, 5));
    uint8_t v[81] = {0};                            /* a pair that doesn't make it: a conflict */
    CHECK(sudoku_geom_calc_text("3+:0,1;12x:2,3,4;4-:9,10;3/:11,12", &b));
    bool out[81];
    v[9] = 2;
    v[10] = 6;
    CHECK(game_conflicts(&b, v, out) == 0);
    v[10] = 5;
    CHECK(game_conflicts(&b, v, out) == 2 && out[9] && out[10]);
    v[9] = v[10] = 0;
    v[11] = 2;
    v[12] = 5;
    CHECK(game_conflicts(&b, v, out) == 2 && out[11] && out[12]);
    v[11] = v[12] = 0;
    v[2] = 5;                                       /* (x: 5 doesn't divide 12) */
    CHECK(game_conflicts(&b, v, out) == 1 && out[2]);
    int seen[MX_QUOT + 1] = {0};
    for (uint32_t seed = 1; seed <= 6; seed++) {    /* made puzzles: every operation shows up */
        uint8_t g[81];
        gen_level_t got;
        CHECK(sudoku_generate(VAR_CALC, GEN_EASY, seed, g, &b, &got) && b.variant == VAR_CALC);
        for (int k = 0; k < b.ncages; k++) {
            seen[b.cage_op[k]]++;
            CHECK(b.cage_op[k] >= MX_SUM && b.cage_op[k] <= MX_QUOT);
        }
    }
    CHECK(seen[MX_SUM] && seen[MX_DIFF] && seen[MX_PROD] && seen[MX_QUOT]);
}

static void test_sdx_edges(void)
{
    char buf[512];
    sdx_puzzle_t p;
    const char *E1 = "379000014060010070080009005435007000090040020000800436900700080040080050850000249";
    /* an .sdm line: Classic, no level; leading spaces and a comment after are fine */
    snprintf(buf, sizeof(buf), "  %s  # Easy #1", E1);
    CHECK(sdx_parse(buf, &p) && p.variant == VAR_CLASSIC && p.level == -1 && p.givens[0] == 3 && p.givens[3] == 0);
    snprintf(buf, sizeof(buf), "%s", E1);
    buf[80] = 0;                                    /* 80 cells */
    CHECK(!sdx_parse(buf, &p));
    snprintf(buf, sizeof(buf), "%s1", E1);          /* 82 */
    CHECK(!sdx_parse(buf, &p));
    /* names or numbers, any case; "-" or nothing: no level */
    snprintf(buf, sizeof(buf), "killer|HARD|%s", E1);
    CHECK(sdx_parse(buf, &p) && p.variant == VAR_KILLER && p.level == GEN_HARD);
    snprintf(buf, sizeof(buf), "11|-|%s", E1);
    CHECK(sdx_parse(buf, &p) && p.variant == VAR_KIDS && p.level == -1);
    snprintf(buf, sizeof(buf), "Kids 4x4||%s", E1);
    CHECK(sdx_parse(buf, &p) && p.variant == VAR_KIDS && p.level == -1);
    snprintf(buf, sizeof(buf), "%d|0|%s", VAR_COUNT, E1);   /* no such variant */
    CHECK(!sdx_parse(buf, &p));
    snprintf(buf, sizeof(buf), "Disjoint Groups|easy|%s", E1);
    CHECK(sdx_parse(buf, &p) && p.variant == VAR_DISJOINT && p.level == GEN_EASY);
    snprintf(buf, sizeof(buf), "non-consecutive|-|%s", E1);
    CHECK(sdx_parse(buf, &p) && p.variant == VAR_NONCONSEC);
    snprintf(buf, sizeof(buf), "Classic|Impossible|%s", E1);
    CHECK(!sdx_parse(buf, &p));
    snprintf(buf, sizeof(buf), "0|0|%sx", E1);      /* a stray character */
    CHECK(!sdx_parse(buf, &p));
    /* packed givens: a-z = 1-26 empty cells, never past 81 */
    snprintf(buf, sizeof(buf), "0|0|zzzc");          /* 26 * 3 + 3 = 81 empty */
    CHECK(sdx_parse(buf, &p) && p.givens[80] == 0);
    snprintf(buf, sizeof(buf), "0|0|zzzd");          /* 82 */
    CHECK(!sdx_parse(buf, &p));
    snprintf(buf, sizeof(buf), "0|0|9zzzb");         /* a digit, then 80 empty */
    CHECK(sdx_parse(buf, &p) && p.givens[0] == 9 && p.givens[1] == 0);
    /* long runs: an empty board, and one given at each end (runs of 26 and more) */
    for (int k = 0; k < 3; k++) {
        uint8_t g[81] = {0};
        if (k >= 1) {
            g[0] = 5;
        }
        if (k == 2) {
            g[80] = 7;
        }
        char giv[82];
        CHECK(sdx_pack_givens(g, giv, sizeof(giv)) > 0);
        snprintf(buf, sizeof(buf), "0|-|%s", giv);
        CHECKF(sdx_parse(buf, &p) && !memcmp(p.givens, g, 81), "long empty runs (%d): %s", k, giv);
    }
    /* pack -> parse, for random givens */
    srand(1);
    for (int t = 0; t < 2000; t++) {
        uint8_t g[81];
        for (int i = 0; i < 81; i++) {
            g[i] = (uint8_t)(rand() % 3 ? 0 : 1 + rand() % 9);
        }
        char giv[82];
        int len = sdx_pack_givens(g, giv, sizeof(giv));
        CHECK(len > 0 && len <= 81);
        snprintf(buf, sizeof(buf), "0|-|%s", giv);
        CHECK(sdx_parse(buf, &p) && !memcmp(p.givens, g, 81));
    }
    /* a Classic puzzle by sound fits one 110-character part (Send by sound) */
    uint8_t g[81];
    puzzle_load(0, g);
    int len = sdx_format(VAR_CLASSIC, -1, g, NULL, NULL, NULL, NULL, true, buf, sizeof(buf));
    CHECKF(len > 0 && len <= 110, "Easy #1 packed: %d characters", len);
    CHECK(sdx_format(VAR_CLASSIC, -1, g, NULL, NULL, NULL, NULL, true, buf, 20) == -1);   /* too small */
    /* a jigsaw with a broken region map doesn't make a board */
    snprintf(buf, sizeof(buf), "Jigsaw|0|%s|%s", E1, "0123");
    static sudoku_geom_t geo;
    CHECK(sdx_parse(buf, &p) && !sdx_geom(&p, &geo));
}

/* the hint engine walks a puzzle to its solution, a right digit each step */
static void test_hints(void)
{
    static sudoku_geom_t board;
    uint8_t vals[81], sol[81];
    struct { int variant, level; uint32_t seed; int builtin; } CASES[] = {
        {VAR_CLASSIC, 0, 0, 0}, {VAR_CLASSIC, 0, 0, 300}, {VAR_CLASSIC, 0, 0, 1599},
        {VAR_X, GEN_MEDIUM, 5, -1}, {VAR_MINI, GEN_HARD, 6, -1}, {VAR_KIDS, GEN_MEDIUM, 7, -1},
        {VAR_KILLER, GEN_EASY, 8, -1}, {VAR_JIGSAW, GEN_EASY, 9, -1}, {VAR_JIG7, GEN_EASY, 10, -1},
        {VAR_JIG6, GEN_EASY, 11, -1}, {VAR_JIG8, GEN_EASY, 12, -1}, {VAR_JIG5, GEN_EASY, 13, -1},
    };
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        const sudoku_geom_t *G;
        if (CASES[i].builtin >= 0) {
            puzzle_load((uint16_t)CASES[i].builtin, vals);
            G = sudoku_geom(VAR_CLASSIC);
        } else {
            gen_level_t got;
            sudoku_generate(CASES[i].variant, (gen_level_t)CASES[i].level, CASES[i].seed, vals, &board, &got);
            G = &board;
        }
        CHECK(sudoku_solve(G, vals, sol));
        int steps = 0;
        sudoku_step_t st;
        bool right = true;
        while (sudoku_next_step(G, vals, sol, &st) && steps < 100) {
            if (st.kind == STEP_WRONG || st.cell < 0 || st.cell > 80 || st.digit != sol[st.cell] || vals[st.cell]) {
                right = false;
                break;
            }
            vals[st.cell] = (uint8_t)st.digit;
            steps++;
        }
        CHECKF(right && !memcmp(vals, sol, 81), "%s: hints reach the solution (%d steps)",
               variant_name(CASES[i].variant), steps);
    }
}

/* ---------------------------------------------------------------- the screens' cores */

#define EXAMPLES "../docs/variant-examples.sdx"   /**< one example puzzle per variant */

/** @brief One example puzzle: its board, givens and solution. */
typedef struct {
    sdx_puzzle_t sp;
    sudoku_geom_t geo;
    uint8_t sol[81];
} example_t;

/* reads the next example from f; false at the end */
static bool example_next(FILE *f, example_t *e)
{
    static char line[4096];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') {
            continue;
        }
        bool ok = sdx_parse(line, &e->sp) && sdx_geom(&e->sp, &e->geo) && sudoku_solve(&e->geo, e->sp.givens, e->sol);
        CHECKF(ok, "example reads and solves: %.40s", line);
        if (ok) {
            return true;
        }
    }
    return false;
}

/* the rules check: no conflict in the givens or the solution of any variant's example; a digit
 * changed in the solution is marked */
static void test_conflicts(void)
{
    static example_t e;
    bool out[81];
    int n = 0;
    FILE *f = fopen(EXAMPLES, "r");
    CHECK(f != NULL);
    while (f && example_next(f, &e)) {
        const char *name = variant_name(e.sp.variant);
        n++;
        CHECKF(game_conflicts(&e.geo, e.sp.givens, out) == 0, "%s: the givens break no rule", name);
        CHECKF(game_conflicts(&e.geo, e.sol, out) == 0, "%s: the solution breaks no rule", name);
        uint8_t v[81];
        memcpy(v, e.sol, 81);
        int c = e.geo.cells[0];
        v[c] = (uint8_t)(v[c] % e.geo.n + 1);          /* another digit: a repeat in its row */
        CHECKF(game_conflicts(&e.geo, v, out) > 0 && out[c], "%s: a wrong digit is marked", name);
    }
    if (f) {
        fclose(f);
    }
    CHECKF(n == VAR_COUNT, "%d examples, one per variant", n);

    /* a variant's own rule, with no repeat: Killer's cage over its sum */
    const sudoku_geom_t *K = NULL;
    f = fopen(EXAMPLES, "r");
    while (f && example_next(f, &e)) {
        if (e.sp.variant == VAR_KILLER) {
            K = &e.geo;
            break;
        }
    }
    if (f) {
        fclose(f);
    }
    CHECK(K && K->ncages > 0);
    if (K) {
        uint8_t v[81] = {0};
        for (int i = 0; i < K->cage_n[0]; i++) {
            v[K->cage_cell[0][i]] = 9;                  /* (9s alone: over any cage's sum but 9) */
        }
        if (K->cage_n[0] > 1 || K->cage_sum[0] < 9) {
            CHECK(game_conflicts(K, v, out) > 0 && out[K->cage_cell[0][0]]);
        }
    }
}

/* a hint for each example's first step: words, the cell highlighted, the button */
static void test_hint_words(void)
{
    static example_t e;
    char text[640];
    uint8_t mark[81];
    FILE *f = fopen(EXAMPLES, "r");
    CHECK(f != NULL);
    while (f && example_next(f, &e)) {
        const char *name = variant_name(e.sp.variant);
        sudoku_step_t st;
        if (!sudoku_next_step(&e.geo, e.sp.givens, e.sol, &st)) {
            continue;
        }
        const char *act = hint_explain(&e.geo, &st, 1, false, text, sizeof(text), mark);
        CHECKF(text[0] && strcmp(act, "More") == 0, "%s: the nudge", name);
        act = hint_explain(&e.geo, &st, 2, false, text, sizeof(text), mark);
        CHECKF(text[0] && strlen(text) < sizeof(text) - 1, "%s: the reason fits: %s", name, text);
        CHECKF(st.cell >= 0 && st.cell < 81 && mark[st.cell] == 2, "%s: the cell is highlighted", name);
        CHECKF(strcmp(act, st.kind == STEP_WRONG ? "Erase it" : "Place it") == 0, "%s: the button", name);
    }
    if (f) {
        fclose(f);
    }
}

/* Share: the QR text, the .sdx line read back the same, its parts and their CRC */
static void test_share(void)
{
    static example_t e;
    static char text[2048], line[2048], back[2048];
    CHECK(share_crc16("123456789", 9) == 0x29B1);     /* CRC-16/CCITT-FALSE's check value */
    FILE *f = fopen(EXAMPLES, "r");
    CHECK(f != NULL);
    while (f && example_next(f, &e)) {
        const int var = e.sp.variant;
        const char *name = variant_name(var);
        CHECKF(share_text(&e.geo, var, e.sp.givens, text, sizeof(text)), "%s: the QR text fits", name);
        if (var == VAR_CLASSIC) {
            CHECKF(strlen(text) == 81 && strspn(text, "0123456789") == 81, "Classic: 81 digits");
        } else {
            CHECKF(strncmp(text, name, strlen(name)) == 0, "%s: the QR text starts with its name", name);
        }
        int len = share_pz_line(&e.geo, var, e.sp.level, e.sp.givens, line, sizeof(line));
        CHECKF(len > 0, "%s: the line fits", name);
        if (len <= 0) {
            continue;
        }
        /* sent in parts, read back */
        int parts = (len + PZ_PART - 1) / PZ_PART;
        back[0] = 0;
        for (int i = 0; i < parts; i++) {
            char msg[176], body[176];
            share_pz_part(0x1A, i, parts, line, len, msg, sizeof(msg));
            const char *star = strrchr(msg, '*');
            CHECKF(strncmp(msg, PZ_ID "$pz ", 6) == 0 && star, "%s: part %d's frame", name, i + 1);
            if (!star) {
                continue;
            }
            size_t blen = (size_t)(star - (msg + 3));
            memcpy(body, msg + 3, blen);
            body[blen] = 0;
            CHECKF(strtoul(star + 1, NULL, 16) == share_crc16(body, blen), "%s: part %d's CRC", name, i + 1);
            unsigned id;
            int pi, pn;
            const char *data;
            CHECKF(share_pz_part_read(body + 3, &id, &pi, &pn, &data) && id == 0x1A && pi == i + 1 && pn == parts,
                   "%s: part %d reads back", name, i + 1);
            strcat(back, data);
        }
        CHECKF(strcmp(back, line) == 0, "%s: the parts make the line", name);
        sdx_puzzle_t sp;
        sudoku_geom_t g;
        CHECKF(sdx_parse(back, &sp) && sp.variant == var && memcmp(sp.givens, e.sp.givens, 81) == 0 &&
               sdx_geom(&sp, &g), "%s: the line reads back the same", name);
    }
    if (f) {
        fclose(f);
    }
    unsigned id;
    int i, n;
    const char *data;
    CHECK(!share_pz_part_read("1A 3/2 abc", &id, &i, &n, &data));   /* part past the count */
    CHECK(!share_pz_part_read("zz", &id, &i, &n, &data));
}

/* the undo history: undo and redo walk the boards back and forth, an edit drops the redo steps, the ring keeps
 * the newest UNDO_MAX */
static void test_history(void)
{
    static board_t undo[UNDO_MAX], redo[UNDO_MAX];
    game_history_t h = {.undo = undo, .redo = redo};
    board_t b;
    memset(&b, 0, sizeof(b));
    game_history_clear(&h);
    CHECK(!game_history_undo(&h, &b) && !game_history_redo(&h, &b));
    for (int i = 1; i <= 3; i++) {                  /* three edits: cell 0 holds 1, 2, 3 */
        game_history_push(&h, &b, false);
        b.val[0] = (uint8_t)i;
    }
    CHECK(game_history_undo(&h, &b) && b.val[0] == 2);
    CHECK(game_history_undo(&h, &b) && b.val[0] == 1);
    CHECK(game_history_redo(&h, &b) && b.val[0] == 2);
    CHECK(h.len == 2 && h.redo_len == 1);
    game_history_push(&h, &b, false);               /* an edit: redo is gone */
    b.val[0] = 9;
    CHECK(h.redo_len == 0 && !game_history_redo(&h, &b) && b.val[0] == 9);
    CHECK(game_history_undo(&h, &b) && b.val[0] == 2);
    game_history_clear(&h);
    for (int i = 0; i < UNDO_MAX + 10; i++) {       /* more than the ring holds: the newest stay */
        b.val[1] = (uint8_t)(i % 250);
        game_history_push(&h, &b, false);
    }
    CHECK(h.len == UNDO_MAX);
    int n = 0;
    while (game_history_undo(&h, &b)) {
        n++;
    }
    CHECK(n == UNDO_MAX && b.val[1] == (uint8_t)(10 % 250));
}

/* importing: a puzzle per line, OpenSudoku's XML, the cells' text, the file names */
static void test_import_parse(void)
{
    uint8_t c[81];
    const char *P = "53..7....6..195....98....6.8...6...34..8.3..17...2...6.6....28....419..5....8..79";
    CHECK(import_parse_cells(P, c) && c[0] == 5 && c[1] == 3 && c[2] == 0 && c[80] == 9);
    char longer[100];
    snprintf(longer, sizeof(longer), "%s5", P);
    CHECK(!import_parse_cells(longer, c));          /* 82 digits: not a puzzle */
    char bad[100];
    snprintf(bad, sizeof(bad), "%s", P);
    bad[10] = 'x';
    CHECK(!import_parse_cells(bad, c));
    static uint8_t cells[4][81];
    char path[] = "/tmp/sudoku_import_XXXXXX";
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    if (fd >= 0) {
        FILE *f = fdopen(fd, "w");
        fprintf(f, "# a comment\n  %s\nnot a puzzle\n%s\n", P, P);
        fclose(f);
        CHECK(import_parse_file(path, false, cells, 4) == 2 && cells[1][0] == 5);
        CHECK(import_parse_file(path, false, cells, 1) == 1);          /* at most max */
        f = fopen(path, "w");
        fprintf(f, "<opensudoku><game data=\"%s\"/><game data='%s'/></opensudoku>\n", P, P);
        fclose(f);
        CHECK(import_parse_file(path, true, cells, 4) == 2 && cells[0][80] == 9);
        remove(path);
    }
    CHECK(import_parse_file("/nonexistent/x.sdm", false, cells, 4) == 0);
    CHECK(is_import_name_ends_with("Book.SDM", ".sdm") && !is_import_name_ends_with("sdm", ".sdm.txt"));
}

/* the daily puzzle: its seed is the date's, its name */
static void test_daily(void)
{
    char buf[48];
    CHECK(daily_seed("2026-11-23") == daily_seed("2026-11-23") && daily_seed("2026-11-23") != daily_seed("2026-11-24"));
    CHECK(daily_seed("") != 0);
    daily_kind_text(VAR_CLASSIC, GEN_HARD, buf, sizeof(buf));
    CHECK(strcmp(buf, "Hard") == 0);
    daily_kind_text(VAR_X, GEN_MEDIUM, buf, sizeof(buf));
    CHECK(strcmp(buf, "X-Sudoku Medium") == 0);
}

/* ---------------------------------------------------------------- run */

typedef struct { const char *name; void (*fn)(void); } test_t;

/* Learn: every lesson has a position (two seeds each), and it's the lesson's: the right variant's board, the
 * step's digit the solution's, a single only the variant's rule makes (or the rule's technique); every variant
 * but Classic, Mini and Kids has a lesson */
static void test_learn(void)
{
    static sudoku_geom_t board;
    static learn_found_t f;
    bool has[VAR_COUNT] = {false};
    CHECK(learn_count() > LEARN_RULES);
    for (int k = 0; k < learn_count(); k++) {
        CHECKF(learn_name(k)[0] && learn_desc(k)[0] && learn_group(k) >= 0 && learn_group(k) < LEARN_GROUPS,
               "lesson %d: name, text, tab", k);
        CHECKF((k < LEARN_RULES) == (learn_variant(k) < 0) && (k < LEARN_RULES) == (learn_group(k) == LEARN_TECHNIQUES),
               "%s: technique lessons first", learn_name(k));
        const int var = learn_variant(k);
        if (var >= 0) {
            CHECKF(!has[var], "%s: one lesson per variant", learn_name(k));
            has[var] = true;
        }
        for (uint32_t seed = 1; seed <= 2; seed++) {
            bool ok = learn_find(k, seed * 7919u, &board, &f);
            CHECKF(ok, "%s: found (seed %u)", learn_name(k), seed);
            if (!ok) {
                continue;
            }
            const sudoku_geom_t *G = var >= 0 ? &board : sudoku_geom(VAR_CLASSIC);
            uint8_t sol[81], givens[81];
            if (var >= 0) {
                memcpy(givens, f.givens, 81);
            } else {
                puzzle_load(f.puzzle, givens);
            }
            CHECKF(G->variant == (var >= 0 ? var : VAR_CLASSIC), "%s: the variant's board", learn_name(k));
            CHECKF(sudoku_solve(G, givens, sol) && f.step.cell >= 0 && f.step.cell < 81 && !f.vals[f.step.cell] &&
                   f.step.digit == sol[f.step.cell], "%s: the step is the solution's", learn_name(k));
            for (int c = 0; c < 81; c++) {
                CHECKF(!f.vals[c] || f.vals[c] == sol[c], "%s: the position is the solution's", learn_name(k));
            }
        }
    }
    for (int v = 0; v < VAR_COUNT; v++) {
        CHECKF(has[v] == (v != VAR_CLASSIC && v != VAR_MINI && v != VAR_KIDS && v != VAR_MINI8), "%s: a lesson",
               variant_name(v));
    }
}

/* Rain (the screen saver): the columns start staggered and fall, a trail is the head (the brightest) and
 * dimmer cells behind it, every digit is 1..9, a column comes round again, the same seed the same rain */
static void test_rain(void)
{
    CHECK(rain_start(42));
    int above = 0;
    for (int c = 0; c < RAIN_COLS; c++) {
        above += rain_head(c) < 0;
    }
    CHECK(above == RAIN_COLS);                      /* nobody in at the start */
    bool seen_head = false, restarted = false;
    int32_t last[RAIN_COLS];
    for (int c = 0; c < RAIN_COLS; c++) {
        last[c] = rain_head(c);
    }
    for (int step = 0; step < 2000; step++) {
        rain_step();
        for (int c = 0; c < RAIN_COLS; c++) {
            int32_t h = rain_head(c);
            if (h < last[c]) {
                restarted = true;                   /* (back above the top) */
            }
            last[c] = h;
            int heads = 0, lit = 0, prev = -1;
            for (int r = 0; r < RAIN_ROWS; r++) {
                uint8_t d, lv = rain_cell(c, r, &d);
                CHECKF(d >= 1 && d <= 9, "rain: digit %d", d);
                CHECKF(lv <= RAIN_HEAD, "rain: level %d", lv);
                if (lv == RAIN_HEAD) {
                    heads++;
                    CHECKF(h >= 0 && (h >> 8) == r, "rain: the head where the column is (%d, %d)", c, r);
                    CHECKF(prev < 0 || prev < RAIN_HEAD, "rain: brighter towards the head (%d)", c);
                }
                if (lv) {
                    CHECKF(prev <= lv || prev == 0, "rain: a trail brightens down to its head (%d, %d)", c, r);
                    lit++;
                }
                prev = lv;
            }
            CHECKF(heads <= 1 && lit <= RAIN_TRAIL_MAX, "rain: one trail a column (%d)", c);
            seen_head |= heads == 1;
        }
    }
    CHECK(seen_head && restarted);
    uint8_t a[RAIN_COLS], b;                        /* the same seed, the same rain */
    CHECK(rain_start(7));
    for (int s = 0; s < 100; s++) {
        rain_step();
    }
    for (int c = 0; c < RAIN_COLS; c++) {
        rain_cell(c, 10, &a[c]);
    }
    CHECK(rain_start(7));
    for (int s = 0; s < 100; s++) {
        rain_step();
    }
    bool same = true;
    for (int c = 0; c < RAIN_COLS; c++) {
        rain_cell(c, 10, &b);
        same &= a[c] == b;
    }
    CHECK(same);
    rain_free();
    CHECK(rain_cell(0, 0, NULL) == 0);
    rain_step();                                    /* (no rain: nothing) */
}

/* Attractor (the screen saver): every one found spreads over much of its box and stays inside it, every
 * point plotted is listed for drawing, the counts stop at ATTR_MAX, and the same seed gives the same
 * shape */
static void test_attractor(void)
{
    static uint32_t dirty[50000];
    CHECK(attr_start(99));
    int kinds[ATTR_KINDS] = {0};
    for (int a = 0; a < 12; a++) {
        if (a) {
            attr_next();
        }
        kinds[attr_kind()]++;
        int n = attr_plot(50000, dirty, 50000);
        int x0, y0, x1, y1;
        attr_box(&x0, &y0, &x1, &y1);
        CHECKF(x0 >= 0 && y0 >= 0 && x1 < ATTR_W && y1 < ATTR_W && x1 > x0 && y1 > y0, "attractor %d: box", a);
        CHECKF(x1 - x0 > ATTR_W / 3 || y1 - y0 > ATTR_W / 3, "attractor %d: fills the screen (%dx%d)", a, x1 - x0, y1 - y0);
        CHECKF(n > 45000, "attractor %d: nearly every point on the grid (%d)", a, n);
        const uint8_t *c = attr_counts();
        int lit = 0, outside = 0;
        for (int y = 0; y < ATTR_W; y++) {
            for (int x = 0; x < ATTR_W; x++) {
                if (c[y * ATTR_W + x]) {
                    lit++;
                    outside += x < x0 || x > x1 || y < y0 || y > y1;
                }
            }
        }
        CHECKF(lit > 2000, "attractor %d (kind %d): spreads (%d pixels)", a, attr_kind(), lit);
        CHECKF(outside == 0, "attractor %d: inside its box (%d outside)", a, outside);
        bool dirty_lit = true;
        for (int i = 0; i < n; i++) {
            dirty_lit &= c[dirty[i]] > 0;
        }
        CHECKF(dirty_lit, "attractor %d: the points listed are lit", a);
    }
    CHECK(kinds[ATTR_CLIFFORD] > 0 && kinds[ATTR_DEJONG] > 0);
    for (int i = 0; i < 400; i++) {                 /* the counts stop at ATTR_MAX */
        attr_plot(50000, NULL, 0);
    }
    const uint8_t *c = attr_counts();
    int top = 0;
    for (int i = 0; i < ATTR_W * ATTR_W; i++) {
        top = c[i] > top ? c[i] : top;
    }
    CHECK(top == ATTR_MAX);
    attr_next();                                    /* the next one: from nothing */
    top = 0;
    for (int i = 0; i < ATTR_W * ATTR_W; i++) {
        top = c[i] > top ? c[i] : top;
    }
    CHECK(top == 0);
    uint32_t h[2] = {0, 0};                         /* the same seed, the same shape */
    for (int k = 0; k < 2; k++) {
        CHECK(attr_start(5));
        attr_plot(20000, NULL, 0);
        for (int i = 0; i < ATTR_W * ATTR_W; i++) {
            h[k] = h[k] * 31 + attr_counts()[i];
        }
    }
    CHECK(h[0] == h[1]);
    attr_free();
    CHECK(!attr_counts() && attr_plot(10, NULL, 0) == 0);
}

/* Boids (the screen saver): birds and hawks stay on the field at their speeds, the flock lines up (their
 * headings agree more than at the random start) and gathers, neighbours come to share a colour (far
 * more than at the random start), the birds keep away from the hawks, each trail follows its bird, and
 * the same seed gives the same flight */
static float boids_order(void)
{
    float sx = 0, sy = 0;
    for (int i = 0; i < BOIDS_N; i++) {
        float vx, vy;
        boids_vel(i, &vx, &vy);
        float v = sqrtf(vx * vx + vy * vy);
        sx += vx / v;
        sy += vy / v;
    }
    return sqrtf(sx * sx + sy * sy) / BOIDS_N;      /* 0: every way, 1: all one way */
}

static float boids_near(int from, int to)
{
    float sum = 0;
    for (int i = from; i < to; i++) {
        float x, y, best = 1e9f;
        boids_at(i, 0, &x, &y);
        for (int j = 0; j < BOIDS_N; j++) {
            float a, b;
            boids_at(j, 0, &a, &b);
            float d = (a - x) * (a - x) + (b - y) * (b - y);
            if (j != i && d < best) {
                best = d;
            }
        }
        sum += sqrtf(best);
    }
    return sum / (to - from);                       /* the mean distance to the nearest bird */
}

static float boids_same(void)
{
    int pairs = 0, same = 0;
    for (int i = 0; i < BOIDS_N; i++) {
        for (int j = i + 1; j < BOIDS_N; j++) {
            float a, b, c, d;
            boids_at(i, 0, &a, &b);
            boids_at(j, 0, &c, &d);
            if ((a - c) * (a - c) + (b - d) * (b - d) < BOIDS_SEE * BOIDS_SEE) {
                pairs++;
                same += boids_colour(i, NULL, NULL) == boids_colour(j, NULL, NULL);
            }
        }
    }
    return pairs ? (float)same / pairs : 0;         /* neighbours of one colour, of all neighbours */
}

static void test_boids(void)
{
    CHECK(boids_start(3));
    float order0 = boids_order(), near0 = boids_near(0, BOIDS_N), same0 = boids_same();
    bool in = true, speed = true, trail = true, colours = true;
    float hawk_gap = 0;
    int samples = 0;
    for (int s = 0; s < 1500; s++) {
        boids_step();
        for (int i = 0; i < BOIDS_ALL; i++) {
            float x, y, px, py, vx, vy;
            boids_at(i, 0, &x, &y);
            boids_at(i, 1, &px, &py);
            boids_vel(i, &vx, &vy);
            float v = sqrtf(vx * vx + vy * vy);
            in &= x >= 0 && y >= 0 && x <= BOIDS_W - 1 && y <= BOIDS_W - 1;
            speed &= i < BOIDS_N ? v >= BOIDS_SPEED_MIN - 0.01f && v <= BOIDS_SPEED_FLEE + 0.01f
                     : fabsf(v - BOIDS_SPEED_HAWK) < 0.01f;
            trail &= fabsf(x - px) <= BOIDS_SPEED_FLEE + 0.01f && fabsf(y - py) <= BOIDS_SPEED_FLEE + 0.01f;
            if (i < BOIDS_N) {
                int before, since, c = boids_colour(i, &before, &since);
                colours &= c >= 0 && c < BOIDS_COLOURS && before >= 0 && before < BOIDS_COLOURS &&
                           (since == 65535 || before != c);
            }
        }
        if (s >= 500 && s % 10 == 0) {
            hawk_gap += boids_near(BOIDS_N, BOIDS_ALL);
            samples++;
        }
    }
    CHECK(in && speed && trail && colours);
    float order1 = boids_order(), near1 = boids_near(0, BOIDS_N), same1 = boids_same();
    CHECKF(order1 > order0 + 0.1f, "boids: line up (%.2f -> %.2f)", order0, order1);
    CHECKF(near1 < near0, "boids: gather (%.1f -> %.1f px)", near0, near1);
    CHECKF(same1 > 0.6f && same1 > same0 + 0.2f, "boids: neighbours share colours (%.2f -> %.2f)", same0, same1);
    hawk_gap /= samples;
    CHECKF(hawk_gap > near1 * 1.5f, "boids: kept away from the hawks (%.1f px, birds %.1f apart)", hawk_gap, near1);
    float a[2];                                     /* the same seed, the same flight */
    for (int k = 0; k < 2; k++) {
        CHECK(boids_start(11));
        for (int s = 0; s < 200; s++) {
            boids_step();
        }
        float y;
        boids_at(7, 0, &a[k], &y);
    }
    CHECK(a[0] == a[1]);
    boids_free();
    boids_step();                                   /* (no flock: nothing) */
}

/* Lissajous (the screen saver): the figure stays on the screen and closes on itself, its phase drifts,
 * after LISS_HOLD steps it has shrunk to the middle and comes back with another ratio, the beam runs on
 * the figure, and the same seed gives the same figures */
static void test_lissajous(void)
{
    liss_start(8);
    int a0, b0, changes = 0;
    liss_ratio(&a0, &b0);
    bool in = true, closed = true, beam_on = true, small_at_change = true;
    int x0, y0, prev_x0 = -1;
    bool moved = false;
    for (int s = 0; s < LISS_HOLD * 4; s++) {
        float before = liss_size();
        liss_step();
        int a, b;
        liss_ratio(&a, &b);
        if (a != a0 || b != b0) {
            changes++;
            small_at_change &= before < 0.01f && liss_size() < 0.01f;
            a0 = a;
            b0 = b;
        }
        int n = liss_segs();
        in &= n > 0 && n <= LISS_SEGS_MAX;
        for (int i = 0; i <= n; i++) {
            int x, y;
            liss_point(i, &x, &y);
            in &= x >= 0 && y >= 0 && x < LISS_W && y < LISS_W;
        }
        int xe, ye;
        liss_point(0, &x0, &y0);
        liss_point(n, &xe, &ye);
        closed &= abs(x0 - xe) <= 1 && abs(y0 - ye) <= 1;
        if (prev_x0 >= 0 && x0 != prev_x0 && liss_size() > 0.99f) {
            moved = true;
        }
        prev_x0 = x0;
        int bx, by;                                 /* the beam: near some point of the figure */
        liss_beam(0, &bx, &by);
        int best = 1 << 30;
        for (int i = 0; i <= n; i++) {
            int x, y;
            liss_point(i, &x, &y);
            int d = (x - bx) * (x - bx) + (y - by) * (y - by);
            best = d < best ? d : best;
        }
        beam_on &= best <= 15 * 15;
    }
    CHECK(in && closed && beam_on && moved);
    CHECKF(changes >= 3 && small_at_change, "lissajous: %d changes, shrunk at them %d", changes, small_at_change);
    int r[2][2];                                    /* the same seed, the same figures */
    for (int k = 0; k < 2; k++) {
        liss_start(21);
        for (int s = 0; s < LISS_HOLD + 50; s++) {
            liss_step();
        }
        liss_point(17, &r[k][0], &r[k][1]);
    }
    CHECK(r[0][0] == r[1][0] && r[0][1] == r[1][1]);
}

/* Pendulum (the screen saver): each pendulum's energy stays put (RK4, no friction) over minutes, the bobs
 * stay on the screen, the trails are continuous and their speeds 0..1, the pendulums started a hair apart
 * swing as one at first and far apart later (chaos), they start again after PEND_RUN frames, and the
 * same seed gives the same swing */
static void test_pendulum(void)
{
    CHECK(pend_start(4));
    float e0[PEND_N], worst = 0;
    for (int k = 0; k < PEND_N; k++) {
        e0[k] = pend_energy(k);
    }
    bool in = true, smooth = true, speeds = true;
    for (int f = 0; f < PEND_RUN - 1; f++) {
        CHECK(!pend_step());
        for (int k = 0; k < PEND_N; k++) {
            float d = fabsf(pend_energy(k) - e0[k]) / fabsf(e0[k]);
            worst = d > worst ? d : worst;
            float x1, y1, x2, y2;
            pend_bobs(k, &x1, &y1, &x2, &y2);
            in &= x1 >= 0 && y1 >= 0 && x2 >= 0 && y2 >= 0 && x1 < PEND_W && y1 < PEND_W && x2 < PEND_W && y2 < PEND_W;
            float ax, ay, af, bx, by, bf;
            pend_trail(k, 0, &ax, &ay, &af);
            pend_trail(k, 1, &bx, &by, &bf);
            smooth &= fabsf(ax - bx) < 60 && fabsf(ay - by) < 60;
            speeds &= af >= 0 && af <= 1;
        }
    }
    CHECKF(worst < 0.01f, "pendulum: energy drifts %.4f", worst);
    CHECK(in && smooth && speeds && pend_trail_len() == PEND_TRAIL);
    CHECK(pend_step() && pend_trail_len() == 1);    /* a new start, the trails forgotten */
    pend_set(2.5f, 1.0f);
    float a[PEND_N][2];
    for (int f = 0; f < 25; f++) {                  /* (1 s: still as one) */
        pend_step();
    }
    pend_angles(0, &a[0][0], &a[0][1]);
    pend_angles(1, &a[1][0], &a[1][1]);
    CHECKF(fabsf(a[0][1] - a[1][1]) < 0.01f, "pendulum: as one at first (%.4f)", fabsf(a[0][1] - a[1][1]));
    for (int f = 0; f < 750; f++) {                 /* (30 s more) */
        pend_step();
    }
    pend_angles(0, &a[0][0], &a[0][1]);
    pend_angles(1, &a[1][0], &a[1][1]);
    CHECKF(fabsf(a[0][1] - a[1][1]) > 0.3f || fabsf(a[0][0] - a[1][0]) > 0.3f,
           "pendulum: apart later (%.3f vs %.3f)", a[0][1], a[1][1]);
    float b[2];                                     /* the same seed, the same swing */
    for (int k = 0; k < 2; k++) {
        CHECK(pend_start(9));
        for (int f = 0; f < 100; f++) {
            pend_step();
        }
        float y;
        pend_angles(2, &b[k], &y);
    }
    CHECK(b[0] == b[1]);
    pend_free();
    CHECK(!pend_step());
}

/* Automata (the screen savers): Game of Life (a blinker, its settling, a glider across the wrapped corner,
 * a dead cell fading), Brian's Brain (a pair fires the four cells beside it, three are too many, across
 * the edges), Langton's ant (its highway), the other rules' own steps on small patterns, every rule running
 * with its states and keys in range, the cyclic rules keep moving, a run starts again after its length,
 * a rule that dies out starts again, and the same seed gives the same runs */
static void test_automata(void)
{
    CHECK(auto_start(1, AUTO_R_LIFE));              /* Life: a blinker turns, then has settled */
    auto_clear();
    auto_set(10, 10, 1);
    auto_set(11, 10, 1);
    auto_set(12, 10, 1);
    CHECK(!auto_step());
    CHECK(auto_state(11, 9) == 1 && auto_state(11, 11) == 1 && auto_state(10, 10) == 0);
    CHECK(auto_key(11, 9) == AUTO_FADE && auto_key(11, 10) == AUTO_FADE + 1 && auto_key(10, 10) == AUTO_FADE - 1);
    CHECK(!auto_step() && auto_state(10, 10) == 1);
    CHECK(auto_step() && auto_generation() == 0);   /* the same board again: settled, a new start */
    auto_clear();                                   /* a glider (down-right) across the corner, and a lone cell */
    const int gx[] = {1, 2, 0, 1, 2}, gy[] = {0, 1, 2, 2, 2};
    for (int k = 0; k < 5; k++) {
        auto_set((AUTO_N - 3 + gx[k]) % AUTO_N, (AUTO_N - 3 + gy[k]) % AUTO_N, 1);
    }
    auto_set(60, 60, 1);
    for (int g = 0; g < 4 * 6; g++) {               /* 6 cells down and right */
        CHECKF(!auto_step(), "life: glider settled at %d", g);
        if (g < AUTO_FADE) {
            CHECK(auto_key(60, 60) == AUTO_FADE - 1 - g);   /* the lone cell fading out */
        }
    }
    bool glider = true;
    for (int k = 0; k < 5; k++) {
        glider &= auto_state((AUTO_N + 3 + gx[k]) % AUTO_N, (AUTO_N + 3 + gy[k]) % AUTO_N) == 1;
    }
    CHECK(glider);

    auto_set_rule(AUTO_R_BRAIN);                    /* Brian's Brain */
    auto_clear();
    for (int k = 0; k < 6; k++) {                   /* (pairs far apart: enough firing not to be too quiet) */
        auto_set(60 + k * 9, 100, 1);
        auto_set(61 + k * 9, 100, 1);
    }
    auto_set(10, 10, 1);                            /* a pair: the four cells beside both fire */
    auto_set(11, 10, 1);
    auto_set(30, 30, 1);                            /* three in a row: above and below the middle see three */
    auto_set(31, 30, 1);
    auto_set(32, 30, 1);
    auto_set(AUTO_N - 1, 50, 1);                    /* a pair across the left and right edges */
    auto_set(0, 50, 1);
    CHECK(!auto_step());
    CHECK(auto_state(10, 9) == 1 && auto_state(11, 9) == 1 && auto_state(10, 11) == 1 && auto_state(11, 11) == 1);
    CHECK(auto_state(9, 9) == 0 && auto_state(10, 10) == 2 && auto_key(10, 9) == AUTO_FADE);   /* firing: just born */
    CHECK(auto_state(31, 29) == 0 && auto_state(31, 31) == 0);
    CHECK(auto_state(AUTO_N - 1, 49) == 1 && auto_state(0, 49) == 1);
    CHECK(!auto_step() && auto_state(10, 10) == 0 && auto_key(10, 10) == AUTO_FADE - 1);
    auto_clear();
    auto_set(5, 5, 1);                              /* nearly nothing firing: too quiet, a new start */
    CHECK(auto_step());

    auto_set_rule(AUTO_R_ANT);                      /* Langton's ant: chaos, then its highway */
    auto_clear();
    while (auto_generation() < 10400) {
        CHECK(!auto_step());
    }
    int px, py, dx0 = 0, dy0 = 0;
    bool highway = true;
    auto_ant(&px, &py);
    CHECK(auto_key(px, py) == AUTO_KEY_ANT);
    for (int k = 0; k < 5; k++) {
        for (int g = 0; g < 13; g++) {              /* (312 steps: three of the highway's 104) */
            auto_step();
        }
        int x, y;
        auto_ant(&x, &y);
        int dx = (x - px + AUTO_N + AUTO_N / 2) % AUTO_N - AUTO_N / 2, dy = (y - py + AUTO_N + AUTO_N / 2) % AUTO_N - AUTO_N / 2;
        if (k == 0) {
            dx0 = dx;
            dy0 = dy;
        }
        highway &= dx == dx0 && dy == dy0 && abs(dx) == 6 && abs(dy) == 6;
        px = x;
        py = y;
    }
    CHECKF(highway, "ant: the highway (%d, %d)", dx0, dy0);

    auto_set_rule(AUTO_R_DAY_NIGHT);                /* Day & Night: born with 3 */
    auto_clear();
    auto_set(10, 10, 1);
    auto_set(11, 10, 1);
    auto_set(12, 10, 1);
    auto_set(70, 70, 1);
    CHECK(!auto_step());
    CHECK(auto_state(11, 9) == 1 && auto_state(11, 11) == 1 && auto_state(10, 10) == 0 && auto_state(70, 70) == 0);

    auto_set_rule(AUTO_R_SEEDS);                    /* Seeds: every live cell dies at once */
    auto_clear();
    auto_set(40, 40, 1);
    auto_set(41, 40, 1);
    CHECK(!auto_step());
    CHECK(auto_state(40, 40) == 0 && auto_state(40, 39) == 1 && auto_state(41, 41) == 1);
    auto_clear();
    CHECK(auto_step() && auto_rule() == AUTO_R_SEEDS);   /* nothing alive: a new start */

    auto_set_rule(AUTO_R_STAR_WARS);                /* Star Wars: a lone cell dies through 2, 3, then 0 */
    auto_clear();
    auto_set(50, 50, 1);
    for (int k = 0; k < 4; k++) {
        auto_set(90 + k % 2, 90 + k / 2, 1);        /* (a block: stays alive) */
    }
    auto_step();
    CHECK(auto_state(50, 50) == 2);
    auto_step();
    CHECK(auto_state(50, 50) == 3);
    auto_step();
    CHECK(auto_state(50, 50) == 0);

    auto_set_rule(AUTO_R_RPS);                      /* rock, paper, scissors: 3 neighbours a state on, not 2 */
    auto_clear();
    auto_set(20, 20, 1);
    auto_set(21, 20, 1);
    auto_set(22, 20, 1);
    auto_step();
    CHECK(auto_state(21, 21) == 1 && auto_state(20, 21) == 0);

    auto_set_rule(AUTO_R_EXCITABLE);                /* excitable: rest -> excited by a neighbour, then on round */
    auto_clear();
    auto_set(30, 30, 1);
    auto_step();
    CHECK(auto_state(31, 31) == 1 && auto_state(30, 30) == 2);
    for (int g = 0; g < auto_states() - 2; g++) {
        auto_step();
    }
    CHECK(auto_state(30, 30) == 0);

    auto_set_rule(AUTO_R_FOREST);                   /* forest: fire spreads to the trees next to it, burns out */
    auto_clear();
    auto_set(60, 60, 2);
    auto_set(61, 60, 1);
    auto_set(62, 60, 1);
    auto_step();
    CHECK(auto_state(60, 60) == 0 && auto_state(61, 60) == 2 && auto_state(62, 60) == 1);
    auto_step();
    CHECK(auto_state(61, 60) == 0 && auto_state(62, 60) == 2);

    bool in = true;                                 /* every rule runs, states and keys in range */
    float moving[2] = {0, 0};
    static uint8_t before[AUTO_CELLS];
    for (int r = 0; r < AUTO_R_COUNT; r++) {
        auto_set_rule(r);
        for (int g = 0; g < 300; g++) {
            auto_step();
        }
        for (int i = 0; i < AUTO_CELLS; i++) {
            before[i] = (uint8_t)auto_state(i % AUTO_N, i / AUTO_N);
        }
        auto_step();
        int changed = 0;
        for (int i = 0; i < AUTO_CELLS; i++) {
            int x = i % AUTO_N, y = i / AUTO_N, st = auto_state(x, y), k = auto_key(x, y);
            in &= st >= 0 && st < auto_states() && k >= 0 && k < AUTO_KEYS && auto_step_ms() > 0;
            changed += st != before[i];
        }
        if (r == AUTO_R_RPS || r == AUTO_R_CYCLIC) {
            moving[r == AUTO_R_CYCLIC] = (float)changed / AUTO_CELLS;
        }
    }
    CHECK(in);
    CHECKF(moving[0] > 0.1f && moving[1] > 0.05f, "automata: cyclic rules keep moving (%.2f, %.2f)", moving[0], moving[1]);

    auto_set_rule(AUTO_R_CYCLIC);                   /* a run starts again after its length, the same rule */
    int n = 0;
    while (!auto_step() && n < 1000) {
        n++;
    }
    CHECK(n == 900 && auto_rule() == AUTO_R_CYCLIC && auto_generation() == 0);
    int st[2];                                      /* the same seed, the same runs */
    for (int k = 0; k < 2; k++) {
        CHECK(auto_start(33, AUTO_R_STAR_WARS));
        for (int g = 0; g < 50; g++) {
            auto_step();
        }
        st[k] = auto_state(17, 23) * 100 + auto_key(40, 41);
    }
    CHECK(st[0] == st[1]);
    auto_free();
    CHECK(!auto_step() && auto_state(0, 0) == 0);
}

/*
 * The 3D automata (saver_automata3d_core.c): births and survival by the 6 or the 26 neighbours, the walls dead,
 * dying states, a crystal held before it starts again, each rule starting again (itself) within its run,
 * every rule running in range,
 * and the same seed giving the same runs.
 */
static void test_automata3d(void)
{
    const int c = (A3_N - 1) / 2;                   /* (the one cell of a patch of 1) */
    CHECK(a3_start(1, A3_R_CRYSTAL));               /* Crystal growth (VN, B1,3/S0-6): a cell grows its 6 */
    CHECK(a3_population() == 1 && a3_state(c, c, c) == 1);
    CHECK(!a3_step() && a3_population() == 7);
    CHECK(a3_state(c, c, c) == 1 && a3_state(c + 1, c, c) == 1 && a3_state(c, c, c - 1) == 1);
    CHECK(a3_state(c + 1, c + 1, c) == 0);          /* (an edge away: 2 live neighbours, not born) */
    for (int g = 1; g < 14; g++) {                  /* grown for its run, then held */
        CHECK(!a3_step());
    }
    int pop = a3_population();
    CHECK(a3_state(0, c, c) == 0 && pop > 100);     /* (not at the walls yet) */
    bool held = true;
    while (a3_generation() < 14 + 16) {
        held &= !a3_step() && a3_population() == pop;
    }
    CHECK(held);
    CHECK(a3_step() && a3_rule() == A3_R_CRYSTAL && a3_generation() == 0 && a3_population() == 1);   /* again */

    a3_set_rule(A3_R_PYRO);                         /* Pyroclastic (Moore, B6-8/S4-7/C10) */
    a3_clear();
    a3_set(10, 10, 10, 1);                          /* a lone cell: dying through its 8 states */
    const int nb[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
    for (int k = 0; k < 6; k++) {                   /* 6 around an empty cell: it is born */
        a3_set(20 + nb[k][0], 20 + nb[k][1], 20 + nb[k][2], 1);
    }
    a3_set(0, 5, 5, 1);                             /* across the walls: no neighbours (no wrap) */
    a3_set(A3_N - 1, 5, 5, 1);
    CHECK(!a3_step());
    CHECK(a3_state(20, 20, 20) == 1 && a3_state(10, 10, 10) == 2);
    CHECK(a3_state(0, 5, 5) == 2 && a3_state(A3_N - 1, 5, 5) == 2);
    for (int s = 3; s < 10; s++) {
        CHECK(!a3_step() && a3_state(10, 10, 10) == s);
    }
    a3_clear();
    a3_set(10, 10, 10, 9);                          /* the last dying state: dead next, then all died out */
    CHECK(!a3_step() && a3_state(10, 10, 10) == 0 && a3_population() == 0);
    CHECK(a3_step() && a3_rule() == A3_R_PYRO && a3_population() > 0);   /* a new start */

    bool in = true;                                 /* every rule runs, states in range */
    for (int r = 0; r < A3_R_COUNT; r++) {
        a3_set_rule(r);
        CHECK(a3_rule() == r && a3_rule_name(r)[0] && a3_population() > 0 && a3_step_ms() > 0);
        for (int g = 0; g < 60 && !a3_step(); g++) {
            const uint8_t *cell = a3_cells();
            int n = 0;
            for (int i = 0; i < A3_CELLS; i++) {
                in &= cell[i] < a3_states();
                n += cell[i] != 0;
            }
            in &= n == a3_population();
        }
    }
    CHECK(in);
    for (int r = 0; r < A3_R_COUNT; r++) {          /* each starts again within its run, the same rule */
        a3_set_rule(r);
        int g = 0;
        while (!a3_step() && g < 1000) {
            g++;
        }
        CHECKF(g < 1000 && a3_rule() == r && a3_generation() == 0, "3D automata: rule %d after %d", r, g);
    }
    int st[2];                                      /* the same seed, the same runs */
    for (int k = 0; k < 2; k++) {
        CHECK(a3_start(77, A3_R_PYRO));
        for (int g = 0; g < 30; g++) {
            a3_step();
        }
        st[k] = a3_population() * 16 + a3_state(15, 16, 17);
    }
    CHECK(st[0] == st[1]);
    a3_free();
    CHECK(!a3_step() && a3_state(0, 0, 0) == 0 && !a3_cells());
}

/*
 * The starfield (saver_stars_core.c): the stars come nearer by the speed and come back far away once past,
 * their streaks point out from the middle, brightness and colours in range, the speed's waves, and the
 * same seed giving the same flights.
 */
static void test_stars(void)
{
    CHECK(stars_start(5));
    int x0, y0, x1, y1, bright, tone;
    CHECK(!stars_get(0, &x0, &y0, &x1, &y1, &bright, &tone));   /* (just placed: no streak yet) */
    static float z[STARS_N];
    bool in = true, outward = true, nearer = true, back = false;
    float lo = 1e9f, hi = 0;
    for (int f = 0; f < STARS_WAVE; f++) {
        for (int i = 0; i < STARS_N; i++) {
            z[i] = stars_depth(i);
        }
        stars_step();
        float v = stars_speed();
        lo = v < lo ? v : lo;
        hi = v > hi ? v : hi;
        for (int i = 0; i < STARS_N; i++) {
            float d = stars_depth(i);
            in &= d >= STARS_NEAR && d <= STARS_FAR;
            if (d == STARS_FAR) {
                back = true;                        /* passed, back far away */
                continue;
            }
            nearer &= fabsf(z[i] - v - d) < 1e-5f;
            if (stars_get(i, &x0, &y0, &x1, &y1, &bright, &tone)) {
                int r0 = (x0 - STARS_W / 2) * (x0 - STARS_W / 2) + (y0 - STARS_W / 2) * (y0 - STARS_W / 2);
                int r1 = (x1 - STARS_W / 2) * (x1 - STARS_W / 2) + (y1 - STARS_W / 2) * (y1 - STARS_W / 2);
                outward &= r1 + 2 * STARS_W >= r0;  /* (the tail nearer the middle, give or take rounding) */
                in &= bright >= 0 && bright <= 255 && tone >= 0 && tone < STARS_TONES;
            }
        }
    }
    CHECK(in && nearer && back);
    CHECK(outward);
    CHECKF(lo > 0.1f * STARS_SPEED && lo < 0.25f * STARS_SPEED && hi > 1.6f * STARS_SPEED && hi < 2.0f * STARS_SPEED,
           "stars: speed %.4f .. %.4f", lo, hi);
    float d[2];                                     /* the same seed, the same flights */
    for (int k = 0; k < 2; k++) {
        CHECK(stars_start(99));
        for (int f = 0; f < 300; f++) {
            stars_step();
        }
        d[k] = stars_depth(17) + stars_depth(300);
    }
    CHECK(d[0] == d[1]);
    stars_free();
    CHECK(!stars_get(0, &x0, &y0, &x1, &y1, &bright, &tone) && stars_depth(0) == 0);
    stars_step();                                   /* (nothing, with no stars) */
}

/**
 * @brief The Mandelbrot pixel value of a point worked out in doubles (the truth, for the saver's floats).
 * @param[in] cx  the point's x
 * @param[in] cy  its y
 * @param[in] max_iter  steps at most
 * @return its value as saver_mandel_core.c makes it, or MANDEL_INSIDE
 */
static uint16_t mandel_truth(double cx, double cy, int max_iter)
{
    double zx = 0, zy = 0;
    for (int n = 0; n < max_iter; n++) {
        const double x2 = zx * zx, y2 = zy * zy;
        if (x2 + y2 > MANDEL_BAILOUT) {
            double nu = n + 1.0 - log2(0.5 * log2(x2 + y2));
            nu = nu < 0 ? 0 : sqrt(nu) * MANDEL_TONE;
            return (uint16_t)(nu > 65534.0 ? 65534.0 : nu);
        }
        zy = 2 * zx * zy + cy;
        zx = x2 - y2 + cx;
    }
    return MANDEL_INSIDE;
}

/* Mandelbrot: points in and out; a key made from the one before matches the points worked out afresh; a frame
 * at 0 is the key through the palette, at 1 the next key's view; a dive ends, and the same seed dives the same */
static void test_mandel(void)
{
    CHECK(mandel_point(0, 0, 100, 1e-6f) == MANDEL_INSIDE);           /* (the main cardioid) */
    CHECK(mandel_point(-1, 0, 100, 1e-6f) == MANDEL_INSIDE);          /* (the bulb left of it) */
    CHECK(mandel_point(-0.1f, 0.75f, 2000, 1e-7f) == MANDEL_INSIDE);  /* (a small bulb: the cycle check) */
    const uint16_t far = mandel_point(2, 2, 100, 1e-6f), near = mandel_point(-0.75f, 0.05f, 2000, 1e-7f);
    CHECK(far != MANDEL_INSIDE && near != MANDEL_INSIDE && near > far);   /* (nearer the edge: more steps) */
    CHECK(mandel_max_iter(0) < mandel_max_iter(5) && mandel_max_iter(1000) == MANDEL_MAX_ITER);
    CHECK(mandel_start(11) && !is_mandel_shown() && !is_mandel_ready());
    /* from a reference orbit (128-bit fixed point, then the differences in floats) against the truth (doubles):
     * a reference inside the set, two on its edge, one outside (its orbit escapes: the points rebase). Near
     * the edge, after a thousand steps, a point is chaotic: plain floats (the point itself rounded) go wrong
     * more often than the reference's way */
    static const float REFS[][2] = {{-0.75f, 0.1f}, {-0.7436447f, 0.1318252f}, {-0.74f, 0.25f}, {0.3f, 0.5f}};
    int near_ok = 0, plain_ok = 0, tried = 0;
    for (size_t r = 0; r < sizeof(REFS) / sizeof(REFS[0]); r++) {
        for (int k = 0; k < 200; k++) {
            const float dx = (float)(k % 20 - 10) * 7.3e-4f, dy = (float)(k / 20 - 5) * 6.1e-4f;
            const uint16_t t = mandel_truth((double)REFS[r][0] + dx, (double)REFS[r][1] + dy, 2000);
            const uint16_t a = mandel_point(REFS[r][0] + dx, REFS[r][1] + dy, 2000, 0);
            const uint16_t b = mandel_point_near(REFS[r][0], REFS[r][1], dx, dy, 2000);
            tried++;
            plain_ok += a == t || (a != MANDEL_INSIDE && t != MANDEL_INSIDE && abs((int)a - (int)t) <= 8);
            near_ok += b == t || (b != MANDEL_INSIDE && t != MANDEL_INSIDE && abs((int)b - (int)t) <= 8);
        }
    }
    CHECKF(near_ok >= tried * 97 / 100 && near_ok >= plain_ok, "mandel: reference's way %d, plain %d of %d right",
           near_ok, plain_ok, tried);
    while (!mandel_work(64)) {
    }
    mandel_advance();
    CHECK(is_mandel_shown() && mandel_level() == 0);
    static uint16_t pal[1024], frame[MANDEL_W * MANDEL_W], prev[MANDEL_W * MANDEL_W];
    for (int i = 0; i < 1024; i++) {
        pal[i] = (uint16_t)(i + 1);
    }
    int same = 0, checked = 0, moved = 0, levels = 0;
    bool frames_ok = true;
    for (int lv = 0; lv < 6; lv++) {
        float cx, cy, d;
        int mx, my;
        mandel_view(&cx, &cy, &d, &mx, &my);
        moved += mx || my;
        CHECK(abs(mx) <= 170 && abs(my) <= 170 && (lv == 0 || (abs(mx) <= MANDEL_STEER && abs(my) <= MANDEL_STEER)));
        const uint16_t *key = mandel_key();
        mandel_frame(frame, 0, pal, 0, 0);          /* at 0: the key itself */
        for (int i = 0; i < MANDEL_W * MANDEL_W; i += 97) {
            frames_ok &= frame[i] == (key[i] == MANDEL_INSIDE ? 0 : pal[key[i] & 1023]);
        }
        mandel_frame(frame, 1, pal, 0, 0);          /* at 1: the middle half, about the next key's middle */
        memcpy(prev, key, sizeof(prev));
        while (!mandel_work(64)) {
        }
        if (is_mandel_dive_end()) {
            break;
        }
        mandel_advance();
        levels++;
        key = mandel_key();
        for (int j = 0; j < MANDEL_W; j += 2) {     /* its even pixels: the key before's, half as far out */
            for (int i = 0; i < MANDEL_W; i += 2) {
                const uint16_t a = key[j * MANDEL_W + i];
                const uint16_t b = prev[(MANDEL_W / 4 + my + j / 2) * MANDEL_W + MANDEL_W / 4 + mx + i / 2];
                checked++;
                same += b == MANDEL_INSIDE || a == b;   /* (an inside one is worked out again) */
            }
        }
        float ncx, ncy, nd;
        int nmx, nmy;
        mandel_view(&ncx, &ncy, &nd, &nmx, &nmy);
        CHECK(fabsf(nd - d / 2) < 1e-12f && fabsf(ncx - (cx + mx * d)) < 1e-6f && fabsf(ncy - (cy + my * d)) < 1e-6f);
        for (int j = 0; j < MANDEL_W; j += 38) {    /* the frame at 1: the new key's view (its even pixels) */
            for (int i = 0; i < MANDEL_W; i += 38) {
                const uint16_t a = key[j * MANDEL_W + i];
                frames_ok &= a == MANDEL_INSIDE || frame[j * MANDEL_W + i] == pal[a & 1023] ||
                             prev[(MANDEL_W / 4 + my + j / 2) * MANDEL_W + MANDEL_W / 4 + mx + i / 2] == MANDEL_INSIDE;
            }
        }
    }
    CHECK(frames_ok);
    CHECKF(same == checked, "mandel: %d of %d reused pixels differ", checked - same, checked);
    CHECK(levels >= 3 && moved >= 2);
    /* deeper than floats reach (a key's pixels a few float steps apart): the key against the truth (doubles),
     * and far better than plain floats would do. Points that escape after a thousand steps near the edge are
     * chaotic: floats' rounding, grown over the orbit, sends some of them a few steps either way, so about 4 in
     * 5 come out right (plain floats here: under 2 in 3; the middle moved exactly) */
    while (mandel_level() < MANDEL_PLAIN_LEVELS + 4 && !is_mandel_dive_end()) {
        while (!mandel_work(720)) {
        }
        mandel_advance();
    }
    CHECK(mandel_level() == MANDEL_PLAIN_LEVELS + 4);
    {
        const uint16_t *key = mandel_key();         /* (pixels against the truth, in doubles) */
        double mx0, my0;
        mandel_middle(&mx0, &my0);
        const double pd = ldexp(1.0, -(MANDEL_D0_EXP + mandel_level()));
        int ok = 0, n = 0, outside = 0, plain_right = 0;
        uint32_t rng = 5;
        for (int k = 0; k < 300; k++) {
            rng = rng * 1103515245u + 12345u;
            const int i = (int)(rng >> 8) % MANDEL_W, j = (int)(rng >> 18) % MANDEL_W;
            const uint16_t t = mandel_truth(mx0 + (i - MANDEL_W / 2) * pd, my0 + (j - MANDEL_W / 2) * pd,
                                            mandel_max_iter(mandel_level())), v = key[j * MANDEL_W + i];
            n++;
            outside += t != MANDEL_INSIDE;
            ok += v == t || (v != MANDEL_INSIDE && t != MANDEL_INSIDE && abs((int)v - (int)t) <= 8);
            const uint16_t p = mandel_point((float)(mx0 + (i - MANDEL_W / 2) * pd), (float)(my0 + (j - MANDEL_W / 2) * pd),
                                            mandel_max_iter(mandel_level()), 0);
            plain_right += p == t || (p != MANDEL_INSIDE && t != MANDEL_INSIDE && abs((int)p - (int)t) <= 8);
        }
        CHECKF(ok >= n * 3 / 4 && ok >= plain_right + n / 10 && outside > n / 4,
               "mandel: deep key: %d of %d pixels right, plain floats %d (%d outside)", ok, n, plain_right, outside);
        float cx, cy, d;
        int mx, my;
        mandel_view(&cx, &cy, &d, &mx, &my);
        CHECK(d == ldexpf(1.0f, -(MANDEL_D0_EXP + MANDEL_PLAIN_LEVELS + 4)));
    }
    uint32_t sig[2];                                /* the same seed, the same dive */
    for (int k = 0; k < 2; k++) {
        CHECK(mandel_start(77));
        for (int l = 0; l < 3; l++) {
            while (!mandel_work(720)) {
            }
            mandel_advance();
        }
        sig[k] = 0;
        for (int i = 0; i < MANDEL_W * MANDEL_W; i += 7) {
            sig[k] = sig[k] * 31u + mandel_key()[i];
        }
    }
    CHECK(sig[0] == sig[1]);
    mandel_free();
    CHECK(!mandel_key());
}

/* Liquid mixing: it starts full, in bands; stirred, the water stays incompressible and calm (no blow-up), the
 * tank stays about full of dye; frames only from fresh colours, faded to black at 0; the same seed, the same */
static void test_fluid(void)
{
    static const uint32_t COLOURS[FLUID_SPOONS] = {0x0000FF, 0x00FF00, 0xFF0000};
    CHECK(fluid_start(9, COLOURS));
    const float cells = (float)FLUID_N * FLUID_N;
    float total = 0;
    for (int k = 0; k < FLUID_SPOONS; k++) {
        total += fluid_dye(k);
        CHECKF(fluid_dye(k) > cells / FLUID_SPOONS * 0.6f, "fluid: band %d holds %.0f", k, fluid_dye(k));
    }
    CHECK(fabsf(total - cells) < 1.0f && fluid_speed() == 0);
    static uint16_t frame[FLUID_SCREEN * FLUID_SCREEN];
    CHECK(!fluid_frame(frame, 256));                /* (nothing handed over yet) */
    CHECK(fluid_publish() && is_fluid_fresh() && !fluid_publish());   /* (not drawn yet: kept) */
    CHECK(fluid_frame(frame, 256) && !is_fluid_fresh() && !fluid_frame(frame, 256));
    const uint16_t *mid = frame + FLUID_SCREEN / 2 * FLUID_SCREEN;   /* (the middle row: blue left, red right) */
    CHECKF(mid[0] == 0x001F && mid[FLUID_SCREEN - 1] == 0xF800, "fluid: %04x .. %04x", mid[0], mid[FLUID_SCREEN - 1]);
    bool calm = true;
    float most_div = 0;
    for (int n = 0; n < 300; n++) {
        fluid_step();
        const float v = fluid_speed(), d = fluid_divergence();
        calm &= v == v && v < 5.0f;                 /* (no NaN, no blow-up) */
        most_div = d > most_div ? d : most_div;
    }
    CHECKF(calm && fluid_speed() > 0.2f, "fluid: speed %.2f", fluid_speed());
    CHECKF(most_div < 0.3f, "fluid: divergence up to %.3f", most_div);
    total = 0;
    for (int k = 0; k < FLUID_SPOONS; k++) {
        total += fluid_dye(k);
    }
    CHECKF(total > cells * 0.8f && total <= cells * 1.001f, "fluid: %.0f of %.0f cells of dye", total, cells);
    CHECK(fluid_publish() && fluid_frame(frame, 0));
    bool black = true;
    for (int i = 0; i < FLUID_SCREEN * FLUID_SCREEN; i += 101) {
        black &= frame[i] == 0;
    }
    CHECK(black);
    float sig[2];                                   /* the same seed, the same stirring */
    for (int k = 0; k < 2; k++) {
        CHECK(fluid_start(33, COLOURS));
        for (int n = 0; n < 50; n++) {
            fluid_step();
        }
        sig[k] = fluid_dye(0) * 3 + fluid_dye(1) * 7 + fluid_speed();
    }
    CHECK(sig[0] == sig[1]);
    fluid_free();
}

/* Water ripples: a still pool shows its floor; a drop's rings spread out round it alike every way, and die away;
 * pictures only when fresh; the same seed, the same rain */
static void test_ripple(void)
{
    static const uint32_t COLOURS[RIPPLE_TONES] = {0x0000FF, 0x00FF00, 0xFFFFFF};
    CHECK(ripple_start(4, COLOURS) && ripple_energy() == 0);
    static uint16_t frame[RIPPLE_SCREEN * RIPPLE_SCREEN];
    CHECK(!ripple_frame(frame) && ripple_publish() && !ripple_publish() && ripple_frame(frame) && !ripple_frame(frame));
    CHECK(frame[0] == 0x07E0 && frame[1] == 0x07E0);   /* (a joint, doubled) */
    const uint16_t tile = frame[(RIPPLE_SCREEN / 2 + 30) * RIPPLE_SCREEN + RIPPLE_SCREEN / 2 + 30];
    CHECK((tile & 0x07E0) == 0 && (tile & 0x1F) > 0x10);   /* (a tile: blue, a little darker at most) */
    const int c = RIPPLE_W / 2;
    ripple_drop(c, c, 6, 3000);
    CHECK(ripple_height(c, c) == -3000 && ripple_height(c + 7, c) == 0);
    const double e0 = ripple_energy();
    bool alike = true;
    for (int n = 0; n < 60; n++) {
        ripple_waves();
        for (int d = 1; d < 70; d += 3) {           /* (alike every way round: across, down, both sides) */
            const int h = ripple_height(c + d, c);
            alike &= h == ripple_height(c - d, c) && h == ripple_height(c, c + d) && h == ripple_height(c, c - d);
        }
    }
    CHECK(alike);
    int far = 0;                                    /* the rings have spread: there's a wave 30 or more cells out */
    for (int d = 30; d < 80; d++) {
        far = abs(ripple_height(c + d, c)) > far ? abs(ripple_height(c + d, c)) : far;
    }
    CHECKF(far > 20, "ripple: farthest wave %d", far);
    for (int n = 0; n < 400; n++) {
        ripple_waves();
    }
    CHECKF(ripple_energy() < e0 * 0.2, "ripple: energy %.3g of %.3g", ripple_energy(), e0);
    double sig[2];                                  /* the same seed, the same rain */
    for (int k = 0; k < 2; k++) {
        CHECK(ripple_start(21, COLOURS));
        for (int n = 0; n < 200; n++) {
            ripple_step();
        }
        sig[k] = ripple_energy();
    }
    CHECK(sig[0] == sig[1] && sig[0] > 0);
    ripple_waves();                                 /* (an odd number of steps: the fields swapped; freed all the same) */
    ripple_free();
    CHECK(ripple_height(0, 0) == 0 && ripple_energy() == 0);
}

/* Cloth (the screen saver): it starts flat at rest, no thread stretched; hanging in the wind for a
 * whole run the threads stretch little, the pins hold the top corners still, nothing goes NaN and the cloth stays on
 * the screen and moves (the wind blows it); then the pins let go one by one and it blows off the screen before
 * CLOTH_FALL frames are up; cloth_map() lands on the particles at the corners of the cells; the same seed, the
 * same wind */
static void test_cloth(void)
{
    CHECK(cloth_start(5));
    CHECKF(cloth_strain() < 0.01f, "cloth: starts stretched %.3f", cloth_strain());
    float p0[3], q[3], worst = 0;
    cloth_pos(0, 0, p0);
    bool sane = true, on = true, moved = false;
    for (int f = 1; f < CLOTH_RUN; f++) {
        CHECK(!cloth_step());
        float s = cloth_strain();
        worst = s > worst ? s : worst;
        sane &= s == s;
        cloth_pos(0, 0, q);
        on &= q[0] == p0[0] && q[1] == p0[1] && q[2] == p0[2];      /* (pinned) */
        float x, y, l;
        cloth_node(CLOTH_N / 2, CLOTH_N - 1, &x, &y, &l);         /* (the bottom edge's middle) */
        on &= x > 0 && x < CLOTH_W && y > 0 && y < CLOTH_W && l >= -1 && l <= 1;
        cloth_pos(CLOTH_N / 2, CLOTH_N - 1, q);
        moved |= fabsf(q[2]) > 40;
    }
    CHECKF(sane && worst < 0.12f, "cloth: stretched %.3f", worst);
    CHECK(on && moved && cloth_pins() == 4);
    float ax, ay, bx, by, l;                        /* (a cell's corner is a particle) */
    cloth_map(3, 6, &ax, &ay);
    cloth_node(3 * CLOTH_SUB, 6 * CLOTH_SUB, &bx, &by, &l);
    CHECK(fabsf(ax - bx) < 0.01f && fabsf(ay - by) < 0.01f);
    int f = 0;
    while (!cloth_step() && f < CLOTH_FALL + 10) {
        f++;
    }
    CHECKF(f < CLOTH_FALL && cloth_pins() == 0, "cloth: blown away after %d frames", f);
    float a[2];                                     /* the same seed, the same wind */
    for (int k = 0; k < 2; k++) {
        CHECK(cloth_start(11));
        for (int g = 0; g < 200; g++) {
            cloth_step();
        }
        cloth_pos(5, 20, q);
        a[k] = q[2];
    }
    CHECK(a[0] == a[1]);
    cloth_free();
}

/* Ising magnet: a flipped spin in a cold, lined-up magnet flips back, and the magnet stays lined up; hot, noise
 * stays noise; quenched cold, noise orders into domains (the energy falls well below noise's 0); each sweep lists
 * exactly the spins that changed; the cycle runs cold, critical, hot and back, then starts again from noise; the
 * same seed is the same run */
static void test_ising(void)
{
    CHECK(ising_start(3) && fabs(ising_magnetisation()) < 0.05 && fabs(ising_energy()) < 0.05);
    for (int y = 0; y < ISING_N; y++) {             /* all up, one down */
        for (int x = 0; x < ISING_N; x++) {
            ising_set(x, y, 1);
        }
    }
    ising_set(7, 9, -1);
    CHECK(ising_energy() == -2.0 + 8.0 / ISING_SPINS);
    ising_changes_clear();
    ising_sweep(0.5);                               /* (cold: the lone spin's flip back lowers the energy by 8) */
    int n;
    const uint16_t *chg = ising_changes(&n);
    CHECK(ising_spin(7, 9) == 1 && n >= 1 && chg[0] == 9 * ISING_N + 7);
    for (int k = 0; k < 50; k++) {
        ising_sweep(1.0);
    }
    CHECKF(ising_magnetisation() > 0.95, "ising: cold magnetisation %.3f", ising_magnetisation());

    static int8_t before[ISING_SPINS];              /* hot: noise, and the changes listed are the spins that changed */
    for (int k = 0; k < 40; k++) {
        ising_sweep(5.0);
    }
    CHECKF(fabs(ising_magnetisation()) < 0.05, "ising: hot magnetisation %.3f", ising_magnetisation());
    CHECKF(ising_energy() > -0.6, "ising: hot energy %.3f", ising_energy());
    for (int i = 0; i < ISING_SPINS; i++) {
        before[i] = (int8_t)ising_spin(i % ISING_N, i / ISING_N);
    }
    ising_changes_clear();
    ising_sweep(5.0);
    chg = ising_changes(&n);
    static uint8_t listed[ISING_SPINS];
    memset(listed, 0, sizeof(listed));
    bool exact = n > ISING_SPINS / 10;
    for (int k = 0; k < n; k++) {
        exact &= !listed[chg[k]];
        listed[chg[k]] = 1;
    }
    for (int i = 0; i < ISING_SPINS; i++) {
        exact &= (ising_spin(i % ISING_N, i / ISING_N) != before[i]) == listed[i];
    }
    CHECK(exact);
    ising_sweep(5.0);                               /* (a second sweep: each spin still listed once) */
    chg = ising_changes(&n);
    memset(listed, 0, sizeof(listed));
    exact = n <= ISING_SPINS;
    for (int k = 0; k < n; k++) {
        exact &= !listed[chg[k]];
        listed[chg[k]] = 1;
    }
    ising_changes_clear();
    CHECK(exact && (ising_changes(&n), n == 0));

    for (int k = 0; k < 300; k++) {                 /* quenched: domains */
        ising_sweep(1.5);
    }
    CHECKF(ising_energy() < -1.6, "ising: quenched energy %.3f", ising_energy());

    /* the cycle: cold at the start, critical, hot, critical, cold; then noise again */
    CHECK(fabs(ising_temp_at(0) - 1.8) < 1e-6 && fabs(ising_temp_at(70 * ISING_RATE) - ISING_TC) < 1e-6 &&
          fabs(ising_temp_at(120 * ISING_RATE) - 3.5) < 1e-6 && fabs(ising_temp_at(190 * ISING_RATE) - ISING_TC) < 1e-6
          && fabs(ising_temp_at(ISING_CYCLE - 1) - 1.8) < 1e-6 && fabs(ising_temp_at(ISING_CYCLE + 5) - 1.8) < 1e-6);
    CHECK(ising_start(8));
    bool restarted = false;
    uint32_t steps = 0;
    while (!restarted && steps <= ISING_CYCLE) {
        restarted = ising_step();
        steps++;
    }
    CHECK(restarted && steps == ISING_CYCLE + 1 && ising_sweeps() == 0 && fabs(ising_magnetisation()) < 0.05);

    double sig[2];                                  /* the same seed, the same run */
    for (int k = 0; k < 2; k++) {
        CHECK(ising_start(21));
        for (int j = 0; j < 20; j++) {
            ising_step();
        }
        sig[k] = ising_energy() * 1000 + ising_magnetisation();
    }
    CHECK(sig[0] == sig[1]);
    ising_free();
    CHECK(ising_spin(0, 0) == 0 && ising_energy() == 0);
}

/* Galaxy collision: while the galaxies are far apart, every star keeps going round its core at its radius (the
 * disks are built on circular orbits, the leapfrog keeps them); the cores come in, pass close, and with friction
 * merge by the end; on the view at the start; seeds differ, the same seed is the same */
static void test_galaxy(void)
{
    CHECK(galaxy_start(5) && !is_galaxy_done() && galaxy_time() == 0);
    static float r0[GALAXY_STARS];
    int shown = 0;
    for (int i = 0; i < GALAXY_STARS; i++) {
        int x, y, tone;
        r0[i] = galaxy_radius(i);
        shown += galaxy_get(i, &x, &y, &tone) && tone >= 0 && tone < GALAXY_TONES && (tone >= 3) == (i >= GALAXY_PER);
    }
    CHECKF(shown == GALAXY_STARS, "galaxy: %d of %d stars on the view at the start", shown, GALAXY_STARS);
    const float apart = galaxy_separation();
    while (galaxy_separation() > apart - 1.0f) {    /* (still far apart: the other core's pull small) */
        galaxy_step();
    }
    float worst = 0;
    for (int i = 0; i < GALAXY_STARS; i++) {
        const float d = fabsf(galaxy_radius(i) - r0[i]) / r0[i];
        worst = d > worst ? d : worst;
    }
    CHECKF(worst < 0.15f, "galaxy: a star's radius changed %.0f%% on the way in", worst * 100);
    float closest = 1e9f;
    while (!is_galaxy_done()) {
        galaxy_step();
        closest = galaxy_separation() < closest ? galaxy_separation() : closest;
    }
    CHECKF(closest < 1.5f && galaxy_separation() < 0.6f, "galaxy: closest %.2f, at the end %.2f", closest,
           galaxy_separation());
    CHECK(galaxy_time() >= GALAXY_END && galaxy_time() < GALAXY_END + 0.1f);
    float sep[3];                                   /* (seeds 7, 7 and 8, part way in) */
    static const uint32_t SEEDS[3] = {7, 7, 8};
    for (int k = 0; k < 3; k++) {
        CHECK(galaxy_start(SEEDS[k]));
        for (int n = 0; n < 500; n++) {
            galaxy_step();
        }
        sep[k] = galaxy_separation() + galaxy_radius(17);
    }
    CHECK(sep[0] == sep[1] && sep[0] != sep[2]);
    galaxy_free();
}

/**
 * @brief Plays a string of columns ("3344") from an empty board, red first.
 * @param[out] g  the game
 * @param[in] cols  the columns, as digits
 * @return false if a move wasn't playable
 */
static bool four_moves(four_t *g, const char *cols)
{
    four_init(g, 0);
    for (; *cols; cols++) {
        if (four_play(g, *cols - '0') < 0) {
            return false;
        }
    }
    return true;
}

/**
 * @brief Four in a row (four_core.c): the rules, Undo, and the board's player at each level.
 */
static void test_four(void)
{
    four_t g;
    CHECK(four_moves(&g, "") && four_turn(&g) == 0 && four_result(&g) == -1);
    four_init(&g, 1);
    CHECK(four_turn(&g) == 1 && four_play(&g, 0) == 0 && four_cell(&g, 0, 0) == 1 && four_turn(&g) == 0);

    /* a win up, across and each way slanted; its cells marked, nothing else */
    CHECK(four_moves(&g, "0101010") && four_result(&g) == 0);
    CHECK(is_four_win_cell(&g, 0, 0) && is_four_win_cell(&g, 0, 3) && !is_four_win_cell(&g, 1, 0));
    CHECK(!is_four_playable(&g, 2) && four_play(&g, 2) == -1);   /* (over: no more moves) */
    CHECK(four_moves(&g, "0011223") && four_result(&g) == 0 && is_four_win_cell(&g, 3, 0));
    CHECK(four_moves(&g, "01122323353") && four_result(&g) == 0);              /* slanted up, red */
    CHECK(is_four_win_cell(&g, 0, 0) && is_four_win_cell(&g, 3, 3) && !is_four_win_cell(&g, 3, 2));
    CHECK(four_moves(&g, "65544343313") && four_result(&g) == 0);              /* slanted down (mirrored) */
    CHECK(four_moves(&g, "0000006") && four_play(&g, 0) == -1 && four_result(&g) == -1);   /* a full column */
    /* no wrapping from the top of one column to the bottom of the next */
    CHECK(four_moves(&g, "000111222333") && four_result(&g) == -1);

    /* Undo puts the board back as it was */
    four_t before;
    CHECK(four_moves(&before, "3324"));
    g = before;
    CHECK(four_play(&g, 5) == 0 && four_undo(&g) == 5 && !memcmp(&g, &before, sizeof(g)));
    four_init(&g, 0);
    CHECK(four_undo(&g) == -1);

    /* random games: a result only for four in a line or a full board, and a draw only when full */
    uint32_t seed = 12345;
    int draws = 0;
    for (int k = 0; k < 300; k++) {
        four_init(&g, k & 1);
        while (four_result(&g) < 0) {
            int c;
            do {
                seed = seed * 1103515245u + 12345u;
                c = (int)((seed >> 16) % FOUR_COLS);
            } while (!is_four_playable(&g, c));
            CHECK(four_play(&g, c) >= 0);
        }
        CHECK(four_result(&g) != 2 || g.moves == FOUR_CELLS);
        draws += four_result(&g) == 2;
        int cells = 0;
        for (int c = 0; c < FOUR_COLS; c++) {
            for (int r = 0; r < FOUR_ROWS; r++) {
                cells += four_cell(&g, c, r) >= 0;
            }
        }
        CHECK(cells == g.moves);
    }

    /* the board's player: takes a win, blocks one, at every level but Easy's slips */
    for (int lv = FOUR_EASY; lv <= FOUR_HARD; lv++) {
        for (uint32_t s = 1; s <= 6; s++) {
            CHECK(four_moves(&g, "040404") && four_best_move(&g, (four_level_t)lv, s, NULL) == 0);   /* red wins up 0 */
            if (lv != FOUR_EASY) {
                CHECK(four_moves(&g, "060616") && four_best_move(&g, (four_level_t)lv, s, NULL) == 6);   /* red blocks yellow's 6 */
            }
        }
    }
    CHECK(four_moves(&g, "0101010") && four_best_move(&g, FOUR_HARD, 1, NULL) == -1);
    uint32_t nodes;
    four_init(&g, 0);
    CHECK(four_best_move(&g, FOUR_HARD, 7, &nodes) == 3 && nodes > 1000 && nodes < 130000);   /* the centre, in budget */

    /* each level beats the one below more often than not (the same seeds: the same games every run) */
    for (int lv = FOUR_MEDIUM; lv <= FOUR_HARD; lv++) {
        int wins = 0, losses = 0;
        for (int k = 0; k < 10; k++) {
            four_init(&g, k & 1);
            uint32_t s = 100 + (uint32_t)k;
            while (four_result(&g) < 0) {
                const int me = four_turn(&g);
                four_play(&g, four_best_move(&g, (four_level_t)(me ? lv - 1 : lv), s += 7919, NULL));
            }
            wins += four_result(&g) == 0;
            losses += four_result(&g) == 1;
        }
        CHECK(wins >= 6 && wins > losses);
    }
}

/**
 * @brief A square's number from its name ("d3": column d, row 3, counted from the top).
 * @param[in] name  the name
 * @return 0..63
 */
static int rv_sq(const char *name)
{
    return (name[1] - '1') * REVERSI_N + (name[0] - 'a');
}

/**
 * @brief A game's final disc margin with both sides playing their best from here (every line of play).
 * @param[in,out] g  the game (left as it was)
 * @param[in] me  whose margin: 0 black, 1 white
 * @return me's discs less the other's at the end
 */
static int rv_exact(reversi_t *g, int me)
{
    if (reversi_result(g) >= 0) {
        return reversi_count(g, me) - reversi_count(g, me ^ 1);
    }
    const bool mine = reversi_turn(g) == me;
    int best = mine ? -100 : 100;
    const uint64_t m = reversi_moves(g);
    for (int sq = 0; sq < 64; sq++) {
        if (m & (1ULL << sq)) {
            reversi_play(g, sq);
            const int v = rv_exact(g, me);
            reversi_undo(g);
            best = mine ? (v > best ? v : best) : (v < best ? v : best);
        }
    }
    return best;
}

/**
 * @brief Reversi (reversi_core.c): the opening, flips, passes, the end, Undo, and the board's player.
 */
static void test_reversi(void)
{
    reversi_t g;
    reversi_init(&g);
    CHECK(reversi_turn(&g) == 0 && reversi_count(&g, 0) == 2 && reversi_count(&g, 1) == 2);
    CHECK(reversi_cell(&g, rv_sq("d4")) == 1 && reversi_cell(&g, rv_sq("e4")) == 0 && reversi_result(&g) == -1);
    const uint64_t first = (1ULL << rv_sq("d3")) | (1ULL << rv_sq("c4")) | (1ULL << rv_sq("f5")) | (1ULL << rv_sq("e6"));
    CHECK(reversi_moves(&g) == first);              /* black's four opening moves */
    CHECK(reversi_play(&g, rv_sq("a1")) == 0 && g.moves == 0);   /* not a move: nothing done */
    reversi_t before = g;
    CHECK(reversi_play(&g, rv_sq("d3")) == (1ULL << rv_sq("d4")));   /* flips d4 */
    CHECK(reversi_count(&g, 0) == 4 && reversi_count(&g, 1) == 1 && reversi_turn(&g) == 1 && g.last == rv_sq("d3"));
    CHECK(reversi_undo(&g) && !memcmp(&g.pos, &before.pos, sizeof(g.pos)) && g.moves == 0 && !reversi_undo(&g));

    /* flips in several directions at once (up-left, up-right, down), and none across an edge */
    memset(&g, 0, sizeof(g));
    g.last = -1;
    g.pos.disc[0] = (1ULL << rv_sq("a1")) | (1ULL << rv_sq("e1")) | (1ULL << rv_sq("c5"));
    g.pos.disc[1] = (1ULL << rv_sq("b2")) | (1ULL << rv_sq("d2")) | (1ULL << rv_sq("c4"));
    CHECK(reversi_play(&g, rv_sq("c3")) == ((1ULL << rv_sq("b2")) | (1ULL << rv_sq("d2")) | (1ULL << rv_sq("c4"))));
    memset(&g, 0, sizeof(g));
    g.pos.disc[0] = 1ULL << rv_sq("a4");            /* h3 then a4 are neighbours by number, not on the board */
    g.pos.disc[1] = 1ULL << rv_sq("h3");
    CHECK(reversi_moves(&g) == 0 && reversi_play(&g, rv_sq("g3")) == 0);

    /* a pass: white with no move after black's, black plays again */
    memset(&g, 0, sizeof(g));
    g.last = -1;
    g.pos.disc[0] = (1ULL << rv_sq("a1"));
    g.pos.disc[1] = (1ULL << rv_sq("b1")) | (1ULL << rv_sq("a2"));
    g.pos.turn = 0;
    /* black c1 takes b1; white (a2) then has no move (a3 empty, nothing to trap), black has a3 */
    CHECK(reversi_play(&g, rv_sq("c1")) == (1ULL << rv_sq("b1")));
    CHECK(reversi_turn(&g) == 0 && g.pos.passed && reversi_result(&g) == -1);
    CHECK(reversi_play(&g, rv_sq("a3")) == (1ULL << rv_sq("a2")));
    CHECK(reversi_count(&g, 1) == 0 && reversi_result(&g) == 0 && reversi_moves(&g) == 0);   /* white wiped out */
    CHECK(reversi_best_move(&g, REVERSI_HARD, 1, NULL) == -1);

    /* random games: discs = 4 + moves, never overlapping, and the end only when neither side can move */
    uint32_t seed = 777;
    for (int k = 0; k < 200; k++) {
        reversi_init(&g);
        while (reversi_result(&g) < 0) {
            const uint64_t m = reversi_moves(&g);
            int n = 0, sqs[64];
            for (int sq = 0; sq < 64; sq++) {
                if (m & (1ULL << sq)) {
                    sqs[n++] = sq;
                }
            }
            seed = seed * 1103515245u + 12345u;
            CHECK(n > 0 && reversi_play(&g, sqs[(seed >> 16) % (uint32_t)n]) != 0);
            CHECK(!(g.pos.disc[0] & g.pos.disc[1]));
        }
        CHECK(reversi_count(&g, 0) + reversi_count(&g, 1) == 4 + g.moves);
        reversi_t other = g;
        other.pos.turn ^= 1;
        CHECK(reversi_moves(&other) == 0);
        while (reversi_undo(&g)) {
        }
        reversi_t start;
        reversi_init(&start);
        CHECK(!memcmp(&g.pos, &start.pos, sizeof(g.pos)));
    }

    /* the board's player: near the end Hard reads to the last disc, so its move keeps the best margin there is
     * (checked against every line of play, 8 squares from the end) */
    seed = 4242;
    for (int k = 0; k < 6; k++) {
        reversi_init(&g);
        while (reversi_result(&g) < 0 && reversi_count(&g, 0) + reversi_count(&g, 1) < 56) {
            seed = seed * 1103515245u + 12345u;
            reversi_play(&g, reversi_best_move(&g, REVERSI_EASY, seed | 1, NULL));
        }
        if (reversi_result(&g) >= 0) {
            continue;
        }
        const int me = reversi_turn(&g);
        int best = -100;
        const uint64_t m = reversi_moves(&g);
        for (int sq = 0; sq < 64; sq++) {
            if (m & (1ULL << sq)) {
                reversi_play(&g, sq);
                const int v = rv_exact(&g, me);
                reversi_undo(&g);
                best = v > best ? v : best;
            }
        }
        const int pick = reversi_best_move(&g, REVERSI_HARD, 9, NULL);
        CHECK(reversi_play(&g, pick) != 0 && rv_exact(&g, me) == best);
    }
    uint32_t nodes;
    reversi_init(&g);
    CHECK(reversi_best_move(&g, REVERSI_HARD, 5, &nodes) >= 0 && nodes > 1000 && nodes < 70000);

    /* each level beats the one below more often than not (the same seeds: the same games every run) */
    for (int lv = REVERSI_MEDIUM; lv <= REVERSI_HARD; lv++) {
        int wins = 0, losses = 0;
        for (int k = 0; k < 6; k++) {
            const int strong = k & 1;                   /* its colour, alternating */
            reversi_init(&g);
            uint32_t s = 200 + (uint32_t)k;
            while (reversi_result(&g) < 0) {
                const int me = reversi_turn(&g);
                CHECK(reversi_play(&g, reversi_best_move(&g, (reversi_level_t)(me == strong ? lv : lv - 1), s += 7919,
                                   NULL)) != 0);
            }
            wins += reversi_result(&g) == strong;
            losses += reversi_result(&g) == (strong ^ 1);
        }
        CHECK(wins >= 4 && wins > losses);
    }
}

/**
 * @brief Plays a Mines game out with the hint alone: it must clear the grid without ever opening a mine.
 * @param[in,out] g  the game, its first cell opened
 * @return true if cleared
 */
static bool mines_play_by_hints(mines_t *g)
{
    while (g->state == MINES_PLAYING) {
        const int c = mines_hint(g);
        if (c < 0 || g->mine[c]) {
            return false;
        }
        mines_open(g, c);
    }
    return g->state == MINES_WON;
}

/**
 * @brief Mines (mines_core.c): the deal, opening, chording, flags, the end, and that every deal can be
 *        cleared by logic (the hint alone clears it).
 */
static void test_mines(void)
{
    static const int SIZE[3][3] = {{10, 8, 12}, {13, 10, 24}, {16, 12, 40}};
    mines_t g;
    for (int lv = MINES_EASY; lv <= MINES_HARD; lv++) {
        for (uint32_t seed = 1; seed <= 40; seed++) {
            mines_init(&g, (mines_level_t)lv, seed * 2654435761u);
            CHECK(g.cols == SIZE[lv][0] && g.rows == SIZE[lv][1] && g.mines == SIZE[lv][2] && g.state == MINES_READY);
            const int n = g.cols * g.rows, first = (int)(seed * 7) % n;
            CHECK(mines_hint(&g) == -1 && mines_view(&g, first) == MINES_HIDDEN);
            CHECK(mines_open(&g, first) > 1 && g.state == MINES_PLAYING && g.tries < 4000);
            int mines = 0;
            for (int c = 0; c < n; c++) {
                mines += g.mine[c];
            }
            CHECK(mines == g.mines && !g.mine[first] && g.num[first] == 0);   /* away from the first: it opens an area */
            CHECK(mines_play_by_hints(&g) && g.opened == n - g.mines && mines_left(&g) == 0);
            CHECK(mines_open(&g, 0) == 0 && !mines_flag(&g, 0));             /* over: nothing more */
        }
    }

    /* flags: on and off, not on open cells; a flagged cell won't open */
    mines_init(&g, MINES_EASY, 99);
    CHECK(mines_flag(&g, 5) && mines_left(&g) == 11 && mines_flag(&g, 5) && mines_left(&g) == 12);   /* before the deal too */
    mines_init(&g, MINES_EASY, 99);
    CHECK(mines_open(&g, 45) > 0);
    int hidden = -1, opened = -1;
    for (int c = 0; c < 80; c++) {
        if (!g.open[c] && hidden < 0) {
            hidden = c;
        }
        if (g.open[c] && g.num[c] && opened < 0) {
            opened = c;
        }
    }
    CHECK(hidden >= 0 && opened >= 0);
    CHECK(mines_flag(&g, hidden) && mines_view(&g, hidden) == MINES_FLAG && mines_left(&g) == 11);
    CHECK(mines_open(&g, hidden) == 0 && !g.open[hidden]);
    CHECK(mines_flag(&g, hidden) && mines_view(&g, hidden) == MINES_HIDDEN && mines_left(&g) == 12);
    CHECK(!mines_flag(&g, opened));

    /* chording: a number with its mines flagged opens the rest; with a flag wrong, it loses */
    int c0 = -1;
    for (int c = 0; c < 80 && c0 < 0; c++) {
        if (!g.open[c] || !g.num[c]) {
            continue;
        }
        int nb_hidden_safe = 0;
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                const int r = c / 10 + dr, col = c % 10 + dc;
                if ((dr || dc) && r >= 0 && r < 8 && col >= 0 && col < 10 && !g.open[r * 10 + col] && !g.mine[r * 10 + col]) {
                    nb_hidden_safe++;
                }
            }
        }
        if (nb_hidden_safe) {
            c0 = c;
        }
    }
    if (c0 >= 0) {
        mines_t ok = g, bad = g;
        CHECK(mines_open(&ok, c0) == 0);                                   /* no flags yet: nothing */
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                const int r = c0 / 10 + dr, col = c0 % 10 + dc, x = r * 10 + col;
                if ((dr || dc) && r >= 0 && r < 8 && col >= 0 && col < 10 && ok.mine[x]) {
                    mines_flag(&ok, x);
                }
            }
        }
        CHECK(mines_open(&ok, c0) > 0 && ok.state != MINES_LOST);
        /* the same count of flags, one on a safe cell instead of a mine: the mine opens */
        int moved = 0;
        for (int dr = -1; dr <= 1 && !moved; dr++) {
            for (int dc = -1; dc <= 1 && !moved; dc++) {
                const int r = c0 / 10 + dr, col = c0 % 10 + dc, x = r * 10 + col;
                if ((dr || dc) && r >= 0 && r < 8 && col >= 0 && col < 10 && !bad.open[x] && !bad.mine[x]) {
                    mines_flag(&bad, x);
                    moved = 1;
                }
            }
        }
        int need = bad.num[c0] - 1;
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                const int r = c0 / 10 + dr, col = c0 % 10 + dc, x = r * 10 + col;
                if ((dr || dc) && r >= 0 && r < 8 && col >= 0 && col < 10 && bad.mine[x] && need > 0) {
                    mines_flag(&bad, x);
                    need--;
                }
            }
        }
        mines_open(&bad, c0);
        CHECK(bad.state == MINES_LOST && bad.mine[bad.boom] && mines_view(&bad, bad.boom) == MINES_BOOM);
        int wrong = 0;
        for (int c = 0; c < 80; c++) {
            wrong += mines_view(&bad, c) == MINES_WRONG;
        }
        CHECK(wrong == 1);
    }

    /* opening a mine loses; the other mines show */
    mines_init(&g, MINES_MEDIUM, 5);
    mines_open(&g, 0);
    int m = 0;
    while (!g.mine[m]) {
        m++;
    }
    CHECK(mines_open(&g, m) == 0 && g.state == MINES_LOST && mines_view(&g, m) == MINES_BOOM && mines_hint(&g) == -1);
}

/**
 * @brief Pairs (pairs_core.c): the deal, matches and misses, turns and scores, the end.
 */
static void test_pairs(void)
{
    static const int CARDS[6] = {16, 20, 30, 48, 60, 70};
    pairs_t g;
    for (int lv = PAIRS_SMALL; lv <= PAIRS_FULL; lv++) {
        for (uint32_t seed = 1; seed <= 30; seed++) {
            pairs_init(&g, (pairs_level_t)lv, 1, 150, seed * 2654435761u);
            const int n = pairs_cards(&g);
            CHECK(n == CARDS[lv] && g.found == 0 && g.moves == 0 && !is_pairs_done(&g));
            int count[256] = {0};
            for (int i = 0; i < n; i++) {
                CHECK(g.face[i] < 150 && g.owner[i] == -1 && !is_pairs_up(&g, i));
                count[g.face[i]]++;
            }
            int pairs = 0;
            for (int f = 0; f < 256; f++) {
                CHECK(count[f] == 0 || count[f] == 2);     /* every face on exactly two cards */
                pairs += count[f] == 2;
            }
            CHECK(pairs == n / 2);
            /* a perfect memory: each card's partner found by looking; no misses, n/2 moves */
            for (int i = 0; i < n; i++) {
                if (g.owner[i] >= 0) {
                    continue;
                }
                int j = i + 1;
                while (g.face[j] != g.face[i]) {
                    j++;
                }
                CHECK(pairs_flip(&g, i) == PAIRS_FIRST && pairs_flip(&g, i) == PAIRS_NONE);   /* (up already) */
                CHECK(pairs_flip(&g, j) == PAIRS_MATCH && is_pairs_up(&g, i) && is_pairs_up(&g, j));
            }
            CHECK(is_pairs_done(&g) && g.moves == n / 2 && g.found == n / 2 && pairs_flip(&g, 0) == PAIRS_NONE);
        }
    }
    /* a small pool still deals (it's raised to the pairs needed); the same seed deals the same */
    pairs_t h;
    pairs_init(&g, PAIRS_LARGE, 1, 3, 77);
    pairs_init(&h, PAIRS_LARGE, 1, 3, 77);
    CHECK(!memcmp(&g, &h, sizeof(g)));

    /* two players: a miss stays up, then turns back at the next card and the turn passes; a match scores
     * and plays again */
    pairs_init(&g, PAIRS_SMALL, 2, 50, 9);
    int a = 0, b = 1;
    while (g.face[b] == g.face[a]) {
        b++;
    }
    CHECK(g.turn == 0 && pairs_flip(&g, a) == PAIRS_FIRST && pairs_flip(&g, b) == PAIRS_MISS);
    CHECK(is_pairs_up(&g, a) && is_pairs_up(&g, b) && g.moves == 1 && g.turn == 0);
    int c = 0;
    while (c == a || c == b) {
        c++;
    }
    CHECK(pairs_flip(&g, c) == PAIRS_FIRST && g.turn == 1 && !is_pairs_up(&g, a) && !is_pairs_up(&g, b));
    int d = 0;
    while (d == c || g.face[d] != g.face[c]) {
        d++;
    }
    CHECK(pairs_flip(&g, d) == PAIRS_MATCH && g.turn == 1 && g.score[1] == 1 && g.owner[c] == 1 && g.owner[d] == 1);
    CHECK(!pairs_hide(&g));                         /* (a match: nothing to turn back) */
    /* the miss turned back by pairs_hide() too */
    pairs_flip(&g, a);
    CHECK(pairs_flip(&g, b) == PAIRS_MISS && pairs_hide(&g) && g.turn == 0 && !is_pairs_up(&g, a));
    /* the rest played out for player 0: who wins is the score's */
    for (int i = 0; i < 16; i++) {
        if (g.owner[i] >= 0) {
            continue;
        }
        int j = i + 1;
        while (g.face[j] != g.face[i]) {
            j++;
        }
        pairs_flip(&g, i);
        CHECK(pairs_flip(&g, j) == PAIRS_MATCH);
    }
    CHECK(is_pairs_done(&g) && g.score[0] == 7 && g.score[1] == 1 && pairs_winner(&g) == 0);
}

/**
 * @brief Every way to fill a 5 x 5 nonogram's rows that matches its row and column clues (to check one
 *        answer), up to 2.
 * @param[in] g  the puzzle (5 x 5)
 * @return 0, 1 or 2 (two or more)
 */
static int nono_count5(const nono_t *g)
{
    int cand[5][32], nc[5] = {0};                   /* each row's patterns that match its clue */
    for (int r = 0; r < 5; r++) {
        for (int m = 0; m < 32; m++) {
            nono_t t = *g;
            for (int c = 0; c < 5; c++) {
                t.mark[r * 5 + c] = (m >> c & 1) ? NONO_FILL : NONO_BLANK;
            }
            if (is_nono_line_done(&t, false, r)) {
                cand[r][nc[r]++] = m;
            }
        }
    }
    int found = 0;
    int idx[5] = {0};
    for (;;) {
        nono_t t = *g;
        for (int r = 0; r < 5; r++) {
            for (int c = 0; c < 5; c++) {
                t.mark[r * 5 + c] = (nc[r] && (cand[r][idx[r]] >> c & 1)) ? NONO_FILL : NONO_BLANK;
            }
        }
        bool ok = true;
        for (int r = 0; r < 5; r++) {
            ok = ok && nc[r] > 0;
        }
        if (ok && is_nono_solved(&t) && ++found >= 2) {
            return 2;
        }
        int r = 0;
        while (r < 5 && ++idx[r] >= nc[r]) {
            idx[r++] = 0;
        }
        if (r == 5) {
            return found;
        }
    }
}

/**
 * @brief Nonogram (nono_core.c): the pictures and clues, the line solver (sound, and only one answer for
 *        what it fills), marks and the solved check.
 */
static void test_nono(void)
{
    static nono_t g, h;
    uint8_t out[NONO_CELLS];
    for (int lv = NONO_5; lv <= NONO_15; lv++) {
        for (uint32_t seed = 1; seed <= 25; seed++) {
            nono_init(&g, (nono_level_t)lv, seed * 2654435761u);
            const int n = g.n;
            CHECK(n == nono_side((nono_level_t)lv) && g.tries >= 1);
            h = g;
            nono_clues(&h);
            CHECK(!memcmp(h.row_clue, g.row_clue, sizeof(g.row_clue)) && !memcmp(h.col_cnt, g.col_cnt, sizeof(g.col_cnt)));
            CHECK(nono_line_solve(&g, out) == 0);   /* the line solver fills it all: the picture */
            int filled = 0;
            for (int c = 0; c < n * n; c++) {
                CHECK(out[c] == g.sol[c] && g.mark[c] == NONO_BLANK);
                filled += g.sol[c];
            }
            CHECK(filled * 4 >= n * n && filled * 4 <= 3 * n * n);
            int empty_lines = 0;
            for (int i = 0; i < n; i++) {
                empty_lines += (g.row_cnt[i] == 0) + (g.col_cnt[i] == 0);
            }
            CHECK(empty_lines <= n / 5);
            if (n == 5) {
                CHECK(nono_count5(&g) == 1);        /* (and it's the only answer) */
            }
            CHECK(!is_nono_solved(&g) && nono_filled(&g) == 0);
            for (int c = 0; c < n * n; c++) {       /* the picture filled, the rest crossed: solved */
                nono_set(&g, c, g.sol[c] ? NONO_FILL : NONO_CROSS);
            }
            CHECK(is_nono_solved(&g) && nono_filled(&g) == filled);
            CHECK(!nono_set(&g, 0, (nono_mark_t)g.mark[0]));       /* (no change) */
            int c0 = 0;
            while (!g.sol[c0]) {
                c0++;
            }
            CHECK(nono_set(&g, c0, NONO_CROSS) && !is_nono_solved(&g));
            CHECK(!is_nono_line_done(&g, false, c0 / n) && !is_nono_line_done(&g, true, c0 % n));
            CHECK(is_nono_line_done(&g, false, (c0 / n + 1) % n) || g.sol[c0] == 0);
        }
    }
    nono_init(&g, NONO_12, 99);
    nono_init(&h, NONO_12, 99);
    CHECK(!memcmp(&g, &h, sizeof(g)));
    /* the solver is sound on any picture: what it settles is the picture's */
    uint32_t s = 12345;
    for (int k = 0; k < 400; k++) {
        memset(&g, 0, sizeof(g));
        g.n = (uint8_t)(k % 2 ? 8 : 5);
        for (int c = 0; c < g.n * g.n; c++) {
            s = s * 1103515245u + 12345u;
            g.sol[c] = (s >> 16) % 100 < 55;
        }
        nono_clues(&g);
        const int left = nono_line_solve(&g, out);
        CHECK(left >= 0);
        for (int c = 0; c < g.n * g.n; c++) {
            CHECK(out[c] == 2 || out[c] == g.sol[c]);
        }
        if (g.n == 5) {
            CHECK(left == 0 ? nono_count5(&g) == 1 : true);
        }
    }
    /* two answers (a diagonal pair either way): not settled; clues that can't fit: -1 */
    memset(&g, 0, sizeof(g));
    g.n = 5;
    g.sol[0] = g.sol[6] = 1;
    nono_clues(&g);
    CHECK(nono_line_solve(&g, out) == 4 && nono_count5(&g) == 2);
    g.row_cnt[0] = 1;
    g.row_clue[0][0] = 5;
    CHECK(nono_line_solve(&g, out) == -1);
}

/**
 * @brief The best the player to move can do, by trying every line (no shortcuts): to check dots_solve().
 * @param[in,out] g  the game (put back)
 * @return the open boxes the player to move ends with, less the other's
 */
static int dots_brute(dots_t *g)
{
    if (is_dots_over(g)) {
        return 0;
    }
    int best = -100;
    for (int l = 0; l < dots_lines(g); l++) {
        const int k = dots_play(g, l);
        if (k < 0) {
            continue;
        }
        const int v = k ? k + dots_brute(g) : -dots_brute(g);
        dots_undo(g);
        best = v > best ? v : best;
    }
    return best;
}

/**
 * @brief Dots and Boxes (dots_core.c): the rules, Undo, the search against trying everything, Hard playing
 *        perfectly at the end, the levels' order.
 */
static void test_dots(void)
{
    dots_t g, h;
    static const int LINES[3] = {24, 40, 60};
    for (int size = 3; size <= 5; size++) {
        dots_init(&g, size, 1);
        CHECK(dots_lines(&g) == LINES[size - 3] && g.turn == 1 && g.moves == 0 && !is_dots_over(&g));
    }
    /* a box: three sides, then the fourth wins it and plays again; a drawn line can't be drawn again */
    dots_init(&g, 3, 0);
    const int H = 12;
    CHECK(dots_play(&g, 0) == 0 && g.turn == 1 && dots_play(&g, 0) == -1 && dots_play(&g, 99) == -1);
    CHECK(dots_play(&g, 3) == 0 && dots_play(&g, H + 0) == 0 && dots_sides(&g, 0) == 3 && g.turn == 1);
    CHECK(dots_play(&g, H + 1) == 1 && g.turn == 1 && g.owner[0] == 1 && g.score[1] == 1 && is_dots_drawn(&g, H + 1));
    CHECK(dots_undo(&g) && g.owner[0] == -1 && g.score[1] == 0 && g.turn == 1 && !is_dots_drawn(&g, H + 1));
    /* random games: the boxes add up; Undo all the way back is the start again */
    uint32_t s = 777;
    for (int k = 0; k < 60; k++) {
        const int size = 3 + k % 3;
        dots_init(&g, size, k & 1);
        h = g;
        while (!is_dots_over(&g)) {
            s = s * 1103515245u + 12345u;
            CHECK(dots_play(&g, dots_best_move(&g, (dots_level_t)(k % 3 == 2 ? DOTS_EASY : k % 3), s, NULL)) >= 0);
        }
        CHECK(g.score[0] + g.score[1] == size * size && dots_winner(&g) == (g.score[0] == g.score[1] ? 2 : g.score[1] > g.score[0]));
        while (dots_undo(&g)) {
        }
        CHECK(!memcmp(&g.owner, &h.owner, sizeof(g.owner)) && g.drawn == 0 && g.score[0] == 0 && g.score[1] == 0 && g.turn == h.turn);
    }
    /* the search against trying everything, and Hard's line keeps the best value, 3 x 3 with 4..8 left */
    for (int k = 0; k < 80; k++) {
        dots_init(&g, 3, 0);
        const int left = 4 + k % 5;
        while (dots_lines(&g) - g.moves > left) {
            s = s * 1103515245u + 12345u;
            dots_play(&g, dots_best_move(&g, DOTS_EASY, s, NULL));
        }
        int v;
        CHECK(dots_solve(&g, 10000000u, &v) && v == dots_brute(&g));
        s = s * 1103515245u + 12345u;
        const int l = dots_best_move(&g, DOTS_HARD, s, NULL);
        const int got = dots_play(&g, l);
        CHECK(got >= 0);
        const int after = is_dots_over(&g) ? 0 : dots_brute(&g);
        CHECK((got ? got + after : -after) == v);
    }
    int v1;
    dots_init(&g, 4, 0);
    CHECK(!dots_solve(&g, 1, &v1));                 /* (over a budget of 1) */
    /* each level beats the one below */
    int wins[2] = {0, 0};
    for (int k = 0; k < 20; k++) {
        for (int pair = 0; pair < 2; pair++) {
            dots_init(&g, 4 + pair, k & 1);
            while (!is_dots_over(&g)) {
                s = s * 1103515245u + 12345u;
                const dots_level_t lv = (dots_level_t)(g.turn == 0 ? pair + 1 : pair);
                dots_play(&g, dots_best_move(&g, lv, s, NULL));
            }
            wins[pair] += dots_winner(&g) == 0;
        }
    }
    CHECK(wins[0] >= 15 && wins[1] >= 15);
}

/**
 * @brief A 3 x 3 order's number among all 9! (to mark the ones reached).
 * @param[in] t  the tiles
 * @return 0..362879
 */
static int slide_index3(const uint8_t *t)
{
    int idx = 0;
    for (int i = 0; i < 9; i++) {
        int smaller = 0;
        for (int j = i + 1; j < 9; j++) {
            smaller += t[j] < t[i];
        }
        idx = idx * (9 - i) + smaller;
    }
    return idx;
}

/**
 * @brief Sliding tiles (slide_core.c): the shuffle, the solvable test against every 3 x 3 order reached
 *        from the solved one, sliding.
 */
static void test_slide(void)
{
    static uint8_t seen[362880];                    /* 3 x 3: every order slid to from the solved one */
    static uint8_t queue[362880][9];
    slide_t g;
    memset(seen, 0, sizeof(seen));
    int head = 0, tail = 0;
    const uint8_t done[9] = {1, 2, 3, 4, 5, 6, 7, 8, 0};
    memcpy(queue[tail++], done, 9);
    seen[slide_index3(done)] = 1;
    while (head < tail) {
        memset(&g, 0, sizeof(g));
        g.n = 3;
        memcpy(g.tile, queue[head++], 9);
        for (int i = 0; i < 9; i++) {
            g.space = g.tile[i] ? g.space : (uint8_t)i;
        }
        const slide_t from = g;
        for (int c = 0; c < 9; c++) {
            g = from;
            if (g.space == c || (g.space / 3 != c / 3 && g.space % 3 != c % 3)) {
                continue;
            }
            /* (slide_tap refuses the solved order: slide by hand there) */
            const int step = g.space / 3 == c / 3 ? (c < g.space ? -1 : 1) : (c < g.space ? -3 : 3);
            for (int at = g.space; at != c; at += step) {
                g.tile[at] = g.tile[at + step];
            }
            g.tile[c] = 0;
            const int idx = slide_index3(g.tile);
            if (!seen[idx]) {
                seen[idx] = 1;
                memcpy(queue[tail++], g.tile, 9);
            }
        }
    }
    CHECK(tail == 181440);                          /* half of all orders */
    int agree = 0;
    for (int k = 0; k < 362880; k += 7) {           /* the parity test says the same */
        uint8_t t[9];
        int rest = k;
        bool used[9] = {false};
        for (int i = 0; i < 9; i++) {
            int f = 1;
            for (int j = 1; j < 9 - i; j++) {
                f *= j;
            }
            int pick = rest / f;
            rest %= f;
            for (int v = 0; v < 9; v++) {
                if (!used[v] && pick-- == 0) {
                    t[i] = (uint8_t)v;
                    used[v] = true;
                    break;
                }
            }
        }
        agree += is_slide_solvable(t, 3) == (seen[slide_index3(t)] == 1);
    }
    CHECK(agree == (362880 + 6) / 7);
    /* shuffles: every tile once, solvable, not solved; 3 x 3 ones among those reached */
    for (int lv = SLIDE_3; lv <= SLIDE_5; lv++) {
        for (uint32_t seed = 1; seed <= 200; seed++) {
            slide_init(&g, (slide_level_t)lv, seed * 2654435761u);
            const int n = g.n, cells = n * n;
            CHECK(n == 3 + lv && g.moves == 0 && !is_slide_solved(&g) && is_slide_solvable(g.tile, n));
            int count[SLIDE_CELLS] = {0};
            for (int i = 0; i < cells; i++) {
                count[g.tile[i]]++;
            }
            for (int v = 0; v < cells; v++) {
                CHECK(count[v] == 1);
            }
            CHECK(g.tile[g.space] == 0);
            if (n == 3) {
                CHECK(seen[slide_index3(g.tile)] == 1);
            }
            /* random taps keep it solvable; two tiles swapped is not */
            uint32_t s = seed;
            for (int k = 0; k < 200 && !is_slide_solved(&g); k++) {
                s = s * 1103515245u + 12345u;
                slide_tap(&g, (int)((s >> 16) % (uint32_t)cells));
            }
            CHECK(is_slide_solvable(g.tile, n));
            const int a = g.tile[0] ? 0 : 2, b = g.tile[1] ? 1 : 2;
            uint8_t t[SLIDE_CELLS];
            memcpy(t, g.tile, sizeof(t));
            const uint8_t x = t[a];
            t[a] = t[b];
            t[b] = x;
            CHECK(!is_slide_solvable(t, n));
        }
    }
    /* a tap: three tiles slid along the row; off the row and column, nothing */
    memset(&g, 0, sizeof(g));
    g.n = 4;
    const uint8_t start[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 13, 14, 15};
    memcpy(g.tile, start, 16);
    g.space = 12;
    CHECK(slide_tap(&g, 0) == 3 && g.space == 0 && g.tile[12] == 9 && g.tile[4] == 1 && g.moves == 3);
    CHECK(slide_tap(&g, 5) == 0 && slide_tap(&g, 0) == 0);
    CHECK(slide_tap(&g, 12) == 3 && g.space == 12 && slide_in_place(&g) == 12);
    CHECK(slide_tap(&g, 15) == 3 && is_slide_solved(&g) && g.moves == 9 && slide_tap(&g, 14) == 0);
}

/**
 * @brief The cells pressed, applied to a grid's lights.
 * @param[in] on  the lights
 * @param[in] presses  the cells pressed, a bit each
 * @param[in] n  the side
 * @return the lights after
 */
static uint64_t lights_apply(uint64_t on, uint64_t presses, int n)
{
    for (int c = 0; c < n * n; c++) {
        on ^= (presses >> c) & 1 ? lights_mask(c, n) : 0;
    }
    return on;
}

/**
 * @brief Lights Out (lights_core.c): the fewest presses against every set of presses on 3 x 3 and 4 x 4, the
 *        patterns that can be cleared, the deal, pressing.
 */
static void test_lights(void)
{
    /* 3 x 3 and 4 x 4: every set of presses tried; the lights it leaves, the fewest presses that leave them */
    static uint8_t fewest[1 << 16];
    for (int n = 3; n <= 4; n++) {
        const int cells = n * n;
        memset(fewest, 0xFF, sizeof(fewest));
        int reached = 0;
        for (uint32_t x = 0; x < (1u << cells); x++) {
            const uint64_t on = lights_apply(0, x, n);
            const int k = __builtin_popcount(x);
            reached += fewest[on] == 0xFF;
            fewest[on] = (uint8_t)(k < fewest[on] ? k : fewest[on]);
        }
        CHECK(reached == (n == 3 ? 512 : 4096));        /* 3 x 3: every pattern; 4 x 4: one in sixteen */
        int right = 0, refused = 0;
        for (uint32_t on = 0; on < (1u << cells); on++) {
            uint64_t p = 1;
            const bool ok = lights_solve(on, n, &p);
            if (fewest[on] == 0xFF) {
                refused += !ok && p == 0;
            } else {
                right += ok && lights_apply(on, p, n) == 0 && __builtin_popcountll(p) == fewest[on];
            }
        }
        CHECK(right == reached && refused == (1 << cells) - reached);
    }
    /* 5 x 5 to 7 x 7: random patterns; what is solved clears, and 5 x 5 clears one in four */
    uint32_t s = 12345;
    for (int n = 5; n <= 7; n++) {
        int ok = 0, cleared = 0;
        for (int k = 0; k < 4000; k++) {
            s = s * 1103515245u + 12345u;
            uint64_t on = s;
            s = s * 1103515245u + 12345u;
            on = (on << 32 | s) & ((1ull << (n * n)) - 1);
            uint64_t p;
            if (lights_solve(on, n, &p)) {
                ok++;
                cleared += lights_apply(on, p, n) == 0;
            }
        }
        CHECK(cleared == ok);
        CHECK(n == 5 ? ok > 800 && ok < 1200 : ok == 4000);
    }
    /* deals: can be cleared, best is the fewest presses, at least n; pressing; restart */
    for (int lv = LIGHTS_3; lv <= LIGHTS_7; lv++) {
        for (uint32_t seed = 1; seed <= 100; seed++) {
            lights_t g;
            lights_init(&g, (lights_level_t)lv, seed * 2654435761u);
            const int n = g.n;
            uint64_t p;
            CHECK(n == 3 + lv && g.presses == 0 && !is_lights_solved(&g) && g.on == g.start);
            CHECK(g.on >> (n * n) == 0 && lights_solve(g.on, n, &p) && __builtin_popcountll(p) == g.best);
            CHECK(g.best >= n && lights_lit(&g) == __builtin_popcountll(g.on));
            CHECK(!lights_press(&g, -1) && !lights_press(&g, n * n) && g.presses == 0);
            int pressed = 0;
            for (int c = 0; c < n * n; c++) {
                if ((p >> c) & 1) {
                    CHECK(lights_press(&g, c));
                    pressed++;
                }
            }
            CHECK(is_lights_solved(&g) && g.presses == pressed && !lights_press(&g, 0));
            lights_restart(&g);
            CHECK(g.on == g.start && g.presses == 0);
        }
    }
    /* a press: a corner switches three, the middle five */
    CHECK(lights_mask(0, 5) == (1ull | 2ull | 1ull << 5));
    CHECK(__builtin_popcountll(lights_mask(12, 5)) == 5 && __builtin_popcountll(lights_mask(48, 7)) == 3);
}

/**
 * @brief Puts stones on a board in turn, from a list of points.
 * @param[out] g  the game (black first)
 * @param[in] pts  the points, "r,c" pairs ("7,7 7,8 ..."), -1 ends it
 * @return false if a stone couldn't go down
 */
static bool five_moves(five_t *g, const int *pts)
{
    five_init(g, 0);
    for (int i = 0; pts[i] >= 0; i += 2) {
        if (!five_play(g, pts[i] * FIVE_N + pts[i + 1])) {
            return false;
        }
    }
    return true;
}

/**
 * @brief One game between two of the board's levels.
 * @param[in] black  black's level
 * @param[in] white  white's level
 * @param[in] seed  the game's seed
 * @param[out] max_nodes  gets the most positions a move took (may be NULL)
 * @return five_result() at the end
 */
static int five_match(five_level_t black, five_level_t white, uint32_t seed, uint32_t *max_nodes)
{
    five_t g;
    five_init(&g, 0);
    uint32_t most = 0;
    while (five_result(&g) < 0) {
        uint32_t nodes;
        const int lv = five_turn(&g) ? white : black;
        const int m = five_best_move(&g, (five_level_t)lv, seed + g.moves * 7919u, &nodes);
        most = nodes > most ? nodes : most;
        if (!five_play(&g, m)) {
            return -2;
        }
    }
    if (max_nodes) {
        *max_nodes = most;
    }
    return five_result(&g);
}

/**
 * @brief Five in a row (five_core.c): a five each way (and six), Undo, the winning line, a draw; the board's
 *        player takes a five, blocks one, blocks an open three, finds a win by fours, and each level beats the
 *        one below.
 */
static void test_five(void)
{
    five_t g;
    /* fives across, down and both slants; a line of four isn't one; six is */
    static const int across[] = {7, 3, 0, 0, 7, 4, 0, 1, 7, 5, 0, 2, 7, 6, 0, 3, 7, 7, -1};
    CHECK(five_moves(&g, across) && five_result(&g) == 0 && g.moves == 9);
    CHECK(is_five_win_cell(&g, 7 * 15 + 3) && is_five_win_cell(&g, 7 * 15 + 7) && !is_five_win_cell(&g, 0));
    CHECK(!is_five_playable(&g, 100) && !five_play(&g, 100));
    CHECK(five_undo(&g) == 7 * 15 + 7 && five_result(&g) == -1 && five_turn(&g) == 0 && five_cell(&g, 7 * 15 + 3) == 0);
    static const int down[] = {14, 14, 0, 0, 13, 14, 1, 0, 12, 14, 2, 0, 11, 14, 3, 0, 9, 9, 4, 0, -1};
    CHECK(five_moves(&g, down) && five_result(&g) == 1 && is_five_win_cell(&g, 4 * 15));
    static const int slant[] = {0, 0, 0, 14, 1, 1, 1, 13, 2, 2, 2, 12, 3, 3, 3, 11, 4, 4, -1};
    CHECK(five_moves(&g, slant) && five_result(&g) == 0 && is_five_win_cell(&g, 2 * 15 + 2));
    static const int back[] = {5, 5, 0, 14, 6, 4, 1, 14, 7, 3, 2, 14, 8, 2, 3, 14, 9, 1, -1};
    CHECK(five_moves(&g, back) && five_result(&g) == 0 && is_five_win_cell(&g, 9 * 15 + 1));
    static const int six[] = {7, 1, 0, 0, 7, 2, 0, 1, 7, 4, 0, 2, 7, 5, 0, 3, 7, 6, 14, 14, 7, 3, -1};
    CHECK(five_moves(&g, six) && five_result(&g) == 0 && is_five_win_cell(&g, 7 * 15 + 1)
          && is_five_win_cell(&g, 7 * 15 + 6));
    static const int edge[] = {0, 11, 1, 0, 0, 12, 1, 1, 0, 13, 1, 2, 0, 14, 1, 3, 1, 4, -1};
    CHECK(five_moves(&g, edge) && five_result(&g) == -1);     /* (four at the edge, no wrap to the next row) */
    /* white first; a full board with no five is a draw */
    five_init(&g, 1);
    CHECK(five_turn(&g) == 1 && five_play(&g, 0) && five_cell(&g, 0) == 1 && five_turn(&g) == 0);
    five_init(&g, 0);
    for (int r = 0; r < 15; r++) {
        for (int c = 0; c < 15; c++) {
            const int want = ((c + 2 * r) / 2) & 1;     /* (pairs, shifted a point a row: no five in any line) */
            g.cell[r * 15 + c] = (uint8_t)(want + 1);
            g.hist[g.moves++] = (uint8_t)(r * 15 + c);
        }
    }
    CHECK(five_result(&g) == 2 && five_best_move(&g, FIVE_HARD, 1, NULL) == -1);

    /* the board's player */
    for (int lv = FIVE_EASY; lv <= FIVE_HARD; lv++) {
        for (uint32_t s = 1; s <= 8; s++) {
            /* black to move with four in a row open at 7,8: takes it (white's four elsewhere waits) */
            static const int win[] = {7, 4, 2, 2, 7, 5, 2, 3, 7, 6, 2, 4, 7, 7, 2, 5, -1};
            CHECK(five_moves(&g, win) && five_best_move(&g, (five_level_t)lv, s, NULL) % 15 % 5 == 3);
            const int m = five_best_move(&g, (five_level_t)lv, s, NULL);
            CHECK(m == 7 * 15 + 8 || m == 7 * 15 + 3);
            if (lv > FIVE_EASY) {
                /* white blocks black's four (closed at one end) */
                static const int block[] = {7, 4, 7, 3, 7, 5, 0, 0, 7, 6, 14, 14, 7, 7, -1};
                CHECK(five_moves(&g, block) && five_best_move(&g, (five_level_t)lv, s, NULL) == 7 * 15 + 8);
                /* white blocks black's open three (at either end) */
                static const int three[] = {7, 6, 6, 6, 7, 7, 6, 7, 7, 8, -1};
                CHECK(five_moves(&g, three));
                const int b = five_best_move(&g, (five_level_t)lv, s, NULL);
                CHECK(b == 7 * 15 + 5 || b == 7 * 15 + 9 || b == 7 * 15 + 4 || b == 7 * 15 + 10);
            }
        }
    }
    /* Hard finds a win by fours: black's broken fours lead to a double four */
    static const int vcf[] = {7, 7, 0, 0, 7, 8, 0, 14, 7, 9, 14, 0, 8, 10, 14, 14, 9, 10, 0, 7,
                              10, 10, 14, 7, 7, 4, 7, 11, -1
                             };
    CHECK(five_moves(&g, vcf) && five_result(&g) == -1 && five_turn(&g) == 0);
    {
        five_t h = g;
        int moves = 0;
        while (five_result(&h) < 0 && moves < 12) {    /* Hard as black, Medium as white: black wins fast */
            const int m = five_best_move(&h, five_turn(&h) ? FIVE_MEDIUM : FIVE_HARD, 3, NULL);
            CHECK(five_play(&h, m));
            moves++;
        }
        CHECK(five_result(&h) == 0 && moves <= 11);
    }
    /* the levels: each beats the one below (both colours) */
    int med_vs_easy = 0, hard_vs_med = 0, games = 0;
    uint32_t most = 0;
    for (uint32_t s = 1; s <= 4; s++) {
        uint32_t n1, n2;
        med_vs_easy += five_match(FIVE_MEDIUM, FIVE_EASY, s, NULL) == 0;
        med_vs_easy += five_match(FIVE_EASY, FIVE_MEDIUM, s, NULL) == 1;
        hard_vs_med += five_match(FIVE_HARD, FIVE_MEDIUM, s, &n1) == 0;
        hard_vs_med += five_match(FIVE_MEDIUM, FIVE_HARD, s, &n2) == 1;
        most = n1 > most ? n1 : most;
        most = n2 > most ? n2 : most;
        games += 2;
    }
    printf("      five: Medium beat Easy %d of %d, Hard beat Medium %d of %d, most positions a move %u\n",
           med_vs_easy, games, hard_vs_med, games, (unsigned)most);
    CHECK(med_vs_easy >= games - 1 && hard_vs_med * 2 > games);
}

/**
 * @brief The seeds on a Mancala board, pits and stores.
 * @param[in] g  the game
 * @return how many
 */
static int mancala_total(const mancala_t *g)
{
    int k = 0;
    for (int i = 0; i < MANCALA_CELLS; i++) {
        k += g->pos.pit[i];
    }
    return k;
}

/**
 * @brief One Mancala game between two of the board's levels.
 * @param[in] rule  the rules
 * @param[in] l0  player 0's level
 * @param[in] l1  player 1's level
 * @param[in] first  who begins
 * @param[in] seed  the game's seed
 * @param[out] max_nodes  gets the most positions a move took (may be NULL)
 * @return mancala_result() at the end, -2 if a move was refused or the seeds didn't add up
 */
static int mancala_match(mancala_rule_t rule, mancala_level_t l0, mancala_level_t l1, int first, uint32_t seed,
                         uint32_t *max_nodes)
{
    mancala_t g;
    mancala_init(&g, first, rule);
    uint32_t most = 0;
    while (mancala_result(&g) < 0) {
        uint32_t nodes;
        const int m = mancala_best_move(&g, mancala_turn(&g) ? l1 : l0, seed + g.moves * 7919u, &nodes);
        most = nodes > most ? nodes : most;
        if (!mancala_play(&g, m, NULL) || mancala_total(&g) != mancala_seeds(&g)) {
            return -2;
        }
    }
    if (max_nodes) {
        *max_nodes = most;
    }
    return mancala_result(&g);
}

/**
 * @brief Checkers' moves counted to a depth (perft).
 * @param[in] p  the position
 * @param[in] depth  moves
 * @return the positions at that depth
 */
static long checkers_perft(const checkers_pos_t *p, int depth)
{
    checkers_move_t m[CHECKERS_MAX_MOVES];
    const int n = checkers_moves(p, m);
    if (depth == 1) {
        return n;
    }
    long t = 0;
    for (int i = 0; i < n; i++) {
        checkers_pos_t q = *p;
        checkers_apply(&q, &m[i]);
        t += checkers_perft(&q, depth - 1);
    }
    return t;
}

/**
 * @brief A Checkers position from pieces at places.
 * @param[out] p  gets it
 * @param[in] turn  0 red, 1 white to move
 * @param[in] pieces  "rX,Y" red man, "RX,Y" red king, "w..", "W.." white, separated by spaces
 */
static void checkers_setup(checkers_pos_t *p, int turn, const char *pieces)
{
    memset(p, 0, sizeof(*p));
    checkers_pos_t start;
    checkers_start(&start);                     /* (the tables) */
    p->turn = (uint8_t)turn;
    for (const char *s = pieces; *s; ) {
        const char k = *s;
        const int x = s[1] - '0', y = s[3] - '0', sq = checkers_sq(x, y);
        const uint32_t b = 1u << sq;
        if (k == 'r') {
            p->man[0] |= b;
        } else if (k == 'R') {
            p->king[0] |= b;
        } else if (k == 'w') {
            p->man[1] |= b;
        } else {
            p->king[1] |= b;
        }
        s += 4;
        while (*s == ' ') {
            s++;
        }
    }
}

/**
 * @brief Checkers: the move counts from the start, compulsory and multiple jumps, crowning, kings, Undo, the end,
 *        and the levels' strength in order.
 */
static void test_checkers(void)
{
    checkers_pos_t p;
    checkers_start(&p);
    static const long PERFT[] = {7, 49, 302, 1469, 7361, 36768};   /* (English draughts' known counts) */
    for (int d = 1; d <= 6; d++) {
        CHECK(checkers_perft(&p, d) == PERFT[d - 1]);
    }
    int x, y;
    for (int sq = 0; sq < CHECKERS_SQ; sq++) {
        checkers_xy(sq, &x, &y);
        CHECK(((x + y) & 1) == 0 && checkers_sq(x, y) == sq);
    }
    CHECK(checkers_sq(1, 0) == -1 && checkers_sq(8, 0) == -1);

    /* a jump is a must: the only moves are the jumps */
    checkers_move_t m[CHECKERS_MAX_MOVES];
    checkers_setup(&p, 0, "r2,2 r6,2 w3,3");
    int n = checkers_moves(&p, m);
    CHECK(n == 1 && m[0].from == checkers_sq(2, 2) && m[0].path[0] == checkers_sq(4, 4) &&
          m[0].caps == 1u << checkers_sq(3, 3));
    /* a double jump goes on to the end; men don't jump backwards */
    checkers_setup(&p, 0, "r0,0 w1,1 w3,3 w3,1");   /* (from 2,2: on over 3,3; not back over 3,1) */
    n = checkers_moves(&p, m);
    CHECK(n == 1 && m[0].n == 2 && m[0].path[1] == checkers_sq(4, 4) && __builtin_popcount(m[0].caps) == 2);
    /* two ways on from a jump: both listed */
    checkers_setup(&p, 0, "r2,0 w3,1 w3,3 w5,3");
    n = checkers_moves(&p, m);
    CHECK(n == 2 && m[0].n == 2 && m[1].n == 2);
    /* a man crowned by a jump stops there, even with another jump in reach for a king */
    checkers_setup(&p, 0, "r1,5 w2,6 w4,6");
    n = checkers_moves(&p, m);
    CHECK(n == 1 && m[0].n == 1 && m[0].crowned);
    checkers_apply(&p, &m[0]);
    CHECK(checkers_at(&p, checkers_sq(3, 7)) == 2 && checkers_at(&p, checkers_sq(2, 6)) == 0);
    /* a king jumps backwards, and a captured piece can't be jumped twice */
    checkers_setup(&p, 0, "R4,4 w3,3 w5,3");
    n = checkers_moves(&p, m);
    CHECK(n == 2 && m[0].n == 1 && m[1].n == 1);
    /* the side with no move loses; a quiet run of 80 moves is a draw */
    checkers_setup(&p, 1, "w1,1 r0,0 r2,0");        /* (the white man: both ways blocked, no jump) */
    CHECK(checkers_result(&p) == 0);
    checkers_setup(&p, 0, "R0,0 W7,7");
    p.quiet = CHECKERS_QUIET;
    CHECK(checkers_result(&p) == 2);
    checkers_setup(&p, 0, "R0,0 W7,7");
    CHECK(checkers_moves(&p, m) == 1);
    checkers_apply(&p, &m[0]);
    CHECK(p.quiet == 1 && p.turn == 1);         /* (a king's step: quiet) */

    /* Undo puts the game back as it was */
    checkers_t *g = malloc(sizeof(*g)), *before = malloc(sizeof(*g));
    checkers_init(g, 0);
    CHECK(!checkers_undo(g));
    uint32_t seed = 99;
    for (int k = 0; k < 10; k++) {
        n = checkers_moves(&g->pos, m);
        seed = seed * 1103515245u + 12345u;
        checkers_play(g, &m[(seed >> 16) % (uint32_t)n]);
    }
    *before = *g;
    n = checkers_moves(&g->pos, m);
    checkers_play(g, &m[0]);
    CHECK(checkers_undo(g) && !memcmp(&g->pos, &before->pos, sizeof(g->pos)) && g->moves == before->moves);
    free(g);
    free(before);

    /* random games end; pieces never overlap, nothing appears from nowhere */
    for (int k = 0; k < 100; k++) {
        checkers_start(&p);
        int plies = 0;
        while (checkers_result(&p) < 0 && plies < 2000) {
            n = checkers_moves(&p, m);
            seed = seed * 1103515245u + 12345u;
            const int before_n = __builtin_popcount(p.man[0] | p.man[1] | p.king[0] | p.king[1]);
            const checkers_move_t mv = m[(seed >> 16) % (uint32_t)n];
            checkers_apply(&p, &mv);
            const uint32_t all[4] = {p.man[0], p.man[1], p.king[0], p.king[1]};
            for (int i = 0; i < 4; i++) {
                for (int j = i + 1; j < 4; j++) {
                    CHECK(!(all[i] & all[j]));
                }
            }
            CHECK(__builtin_popcount(p.man[0] | p.man[1] | p.king[0] | p.king[1]) ==
                  before_n - __builtin_popcount(mv.caps));
            plies++;
        }
        CHECK(checkers_result(&p) >= 0);
    }

    /* the levels: Medium beats Easy, Hard does better than Medium (each side in turn) */
    for (int pair = 0; pair < 2; pair++) {
        const checkers_level_t weak = pair ? CHECKERS_MEDIUM : CHECKERS_EASY, strong = weak + 1;
        int won = 0, lost = 0;
        for (int k = 0; k < 4; k++) {
            checkers_start(&p);
            const int strong_side = k & 1;
            while (checkers_result(&p) < 0) {
                checkers_move_t mv;
                CHECK(checkers_best_move(&p, p.turn == strong_side ? strong : weak, (uint32_t)(k * 7919 + p.quiet +
                                         p.turn + 1), &mv, NULL));
                checkers_apply(&p, &mv);
            }
            const int r = checkers_result(&p);
            won += r == strong_side;
            lost += r == !strong_side;
        }
        CHECK(won > lost && won >= 2);
    }
}

/**
 * @brief Sea battle: fleets apart, shots and sinking, the water round a sunk ship, the end, and the gunners'
 *        aim in order (and none of them firing twice at a cell, or peeking).
 */
static void test_sea(void)
{
    uint32_t seed = 4242;
    for (int k = 0; k < 500; k++) {             /* fleets: the right ships, never touching */
        sea_grid_t g;
        sea_deal(&g, &seed);
        int cells[SEA_SHIPS + 1] = {0};
        for (int c = 0; c < SEA_CELLS; c++) {
            cells[g.ship[c]]++;
            const int x = c % SEA_N, y = c / SEA_N;
            for (int yy = y - 1; yy <= y + 1 && g.ship[c]; yy++) {
                for (int xx = x - 1; xx <= x + 1; xx++) {
                    if (xx >= 0 && yy >= 0 && xx < SEA_N && yy < SEA_N) {
                        const int o = g.ship[yy * SEA_N + xx];
                        CHECK(!o || o == g.ship[c]);
                    }
                }
            }
        }
        for (int i = 0; i < SEA_SHIPS; i++) {
            CHECK(cells[i + 1] == sea_ship_len(i));
        }
    }

    /* a miss, a hit, a sink (the water round it cleared), a shot again at a cell refused; turns pass */
    sea_t s;
    sea_init(&s, 0, 7);
    memset(&s.grid[1], 0, sizeof(s.grid[1]));
    for (int i = 0; i < 2; i++) {
        s.grid[1].ship[55 + i] = 5;             /* (the destroyer, 2 long, at row 5, columns 5-6) */
    }
    for (int k = 0; k < 4; k++) {
        s.grid[1].hits[k] = (uint8_t)sea_ship_len(k);   /* (the others already sunk) */
    }
    CHECK(sea_fire(&s, 0) == SEA_SHOT_MISS && s.turn == 1 && s.grid[1].seen[0] == SEA_MISS);
    CHECK(sea_fire(&s, 99) != SEA_SHOT_BAD && s.turn == 0);   /* (the board's shot) */
    CHECK(sea_fire(&s, 0) == SEA_SHOT_BAD && s.turn == 0);
    CHECK(sea_fire(&s, 55) == SEA_SHOT_HIT && s.grid[1].seen[55] == SEA_HIT);
    sea_fire(&s, 98);
    CHECK(sea_result(&s) < 0 && sea_fire(&s, 56) == SEA_SHOT_SUNK);
    CHECK(s.grid[1].seen[55] == SEA_SUNK && s.grid[1].seen[56] == SEA_SUNK && s.grid[1].seen[44] == SEA_CLEAR &&
          s.grid[1].seen[67] == SEA_CLEAR && s.grid[1].seen[58] == SEA_UNKNOWN);
    CHECK(sea_result(&s) == 0 && sea_fire(&s, 33) == SEA_SHOT_BAD);

    /* the gunners: each shot new, a whole fleet sunk, fewer shots the harder; none sees a ship before it's hit */
    double avg[3];
    for (int level = 0; level < 3; level++) {
        long total = 0;
        for (int k = 0; k < 300; k++) {
            sea_init(&s, 1, (uint32_t)(k * 2654435761u + 1));
            int shots = 0;
            while (sea_result(&s) < 0 && shots <= SEA_CELLS) {
                s.turn = 1;
                const int c = sea_ai_shot(&s.grid[0], (sea_level_t)level, &seed);
                CHECK(c >= 0 && s.grid[0].seen[c] == SEA_UNKNOWN);
                sea_grid_t moved = s.grid[0];   /* (the same knowledge, the ships not yet hit elsewhere) */
                for (int i = 0; i < SEA_CELLS; i++) {
                    if (moved.seen[i] == SEA_UNKNOWN) {
                        moved.ship[i] = (uint8_t)((i * 7 + k) % 6 == 0);
                    }
                }
                uint32_t s1 = seed, s2 = seed;
                CHECK(sea_ai_shot(&s.grid[0], (sea_level_t)level, &s1) == sea_ai_shot(&moved, (sea_level_t)level, &s2));
                sea_fire(&s, c);
                shots++;
            }
            CHECK(sea_result(&s) == 1);
            total += shots;
        }
        avg[level] = (double)total / 300;
    }
    CHECK(avg[0] > avg[1] + 5 && avg[1] > avg[2] + 2 && avg[2] < 45);
}

/**
 * @brief A Morris position from its pieces.
 * @param[out] p  gets it
 * @param[in] turn  the side to move
 * @param[in] white  white's points
 * @param[in] black  black's
 * @param[in] hand_w  white's pieces in hand
 * @param[in] hand_b  black's
 */
static void morris_setup(morris_pos_t *p, int turn, uint32_t white, uint32_t black, int hand_w, int hand_b)
{
    morris_start(p);
    p->men[0] = white;
    p->men[1] = black;
    p->hand[0] = (uint8_t)hand_w;
    p->hand[1] = (uint8_t)hand_b;
    p->turn = (uint8_t)turn;
}

/**
 * @brief A set of Morris points from grid places.
 * @param[in] n  how many
 * @param[in] xy  their columns and rows, in pairs
 * @return the set
 */
static uint32_t morris_pts(int n, const int *xy)
{
    uint32_t s = 0;
    for (int i = 0; i < n; i++) {
        s |= 1u << morris_point(xy[2 * i], xy[2 * i + 1]);
    }
    return s;
}

/**
 * @brief Morris: the board's points and lines, the placing moves counted, mills and what they may take,
 *        moving and flying, the ends, Undo, random games keeping count of the pieces, and the levels in order.
 */
static void test_morris(void)
{
    int edges = 0;
    for (int a = 0; a < MORRIS_POINTS; a++) {
        int x, y;
        morris_xy(a, &x, &y);
        CHECK(morris_point(x, y) == a);
        for (int b = 0; b < MORRIS_POINTS; b++) {
            CHECK(is_morris_adjacent(a, b) == is_morris_adjacent(b, a));
            edges += is_morris_adjacent(a, b);
        }
    }
    CHECK(edges == 2 * 32 && morris_point(1, 0) < 0 && morris_point(3, 3) < 0);
    CHECK(is_morris_adjacent(morris_point(0, 0), morris_point(3, 0)) &&
          is_morris_adjacent(morris_point(3, 0), morris_point(3, 1)) &&
          !is_morris_adjacent(morris_point(0, 0), morris_point(1, 1)));

    morris_pos_t p;
    morris_move_t m[MORRIS_MAX_MOVES];
    morris_start(&p);
    CHECK(morris_moves(&p, m) == 24 && morris_phase(&p, 0) == 0 && morris_result(&p) < 0);

    /* a mill by placing: one move per piece it can take, never one in a mill while others are free */
    const int W[] = {0, 0, 3, 0}, B_MILL[] = {0, 6, 3, 6, 6, 6}, B_FREE[] = {2, 2};
    morris_setup(&p, 0, morris_pts(2, W), morris_pts(3, B_MILL) | morris_pts(1, B_FREE), 7, 5);
    int n = morris_moves(&p, m), takes = 0;
    for (int i = 0; i < n; i++) {
        if (m[i].to == morris_point(6, 0)) {
            takes++;
            CHECK(m[i].take == morris_point(2, 2));
        } else {
            CHECK(m[i].take < 0);
        }
    }
    CHECK(takes == 1);
    morris_setup(&p, 0, morris_pts(2, W), morris_pts(3, B_MILL), 7, 6);   /* (all in a mill: any may go) */
    n = morris_moves(&p, m);
    takes = 0;
    for (int i = 0; i < n; i++) {
        takes += m[i].to == morris_point(6, 0);
    }
    CHECK(takes == 3);
    for (int i = 0; i < n; i++) {
        if (m[i].to == morris_point(6, 0)) {
            morris_apply(&p, &m[i]);
            break;
        }
    }
    CHECK(__builtin_popcount(p.men[1]) == 2 && p.hand[0] == 6 && p.turn == 1 &&
          is_morris_in_mill(p.men[0], morris_point(3, 0)));

    /* moving along the lines; flying with three; fewer than three, or shut in, loses */
    const int W4[] = {0, 0, 6, 0, 0, 6, 6, 6}, B4[] = {3, 1, 3, 5, 1, 3, 5, 3};
    morris_setup(&p, 0, morris_pts(4, W4), morris_pts(4, B4), 0, 0);
    n = morris_moves(&p, m);
    CHECK(n == 8 && morris_phase(&p, 0) == 1);  /* (each corner: two ways along its sides) */
    for (int i = 0; i < n; i++) {
        CHECK(is_morris_adjacent(m[i].from, m[i].to));
    }
    const int W3[] = {0, 0, 6, 0, 0, 6};
    morris_setup(&p, 0, morris_pts(3, W3), morris_pts(4, B4), 0, 0);
    n = morris_moves(&p, m);
    int flights = 0;                            /* (anywhere: each piece to each empty point, once per take) */
    for (int i = 0; i < n; i++) {
        flights += i == 0 || m[i].from != m[i - 1].from || m[i].to != m[i - 1].to;
    }
    CHECK(morris_phase(&p, 0) == 2 && flights == 3 * (24 - 7) && n > flights);
    const int W2[] = {0, 0, 6, 0};
    morris_setup(&p, 0, morris_pts(2, W2), morris_pts(4, B4), 0, 0);
    CHECK(morris_result(&p) == 1);
    const int SHUT_B[] = {3, 0, 0, 3, 6, 3, 3, 6};  /* (white's four corners boxed in by black on the sides) */
    morris_setup(&p, 0, morris_pts(4, W4), morris_pts(4, SHUT_B), 0, 0);
    CHECK(morris_moves(&p, m) == 0 && morris_result(&p) == 1);
    morris_setup(&p, 0, morris_pts(4, W4), morris_pts(4, B4), 0, 0);
    p.quiet = MORRIS_QUIET;
    CHECK(morris_result(&p) == 2);

    /* Undo, and random games: every piece placed, kept or taken; the game ends */
    morris_t *g = malloc(sizeof(*g)), *before = malloc(sizeof(*g));
    morris_init(g, 0);
    CHECK(!morris_undo(g));
    uint32_t seed = 31;
    for (int k = 0; k < 200; k++) {
        morris_init(g, k & 1);
        int plies = 0;
        while (morris_result(&g->pos) < 0 && plies < 2000) {
            n = morris_moves(&g->pos, m);
            seed = seed * 1103515245u + 12345u;
            if (plies == 7) {
                *before = *g;
            }
            morris_play(g, &m[(seed >> 16) % (uint32_t)n]);
            plies++;
            CHECK(!(g->pos.men[0] & g->pos.men[1]) && !(g->pos.men[0] >> 24) && !(g->pos.men[1] >> 24));
            for (int s = 0; s < 2; s++) {
                CHECK(__builtin_popcount(g->pos.men[s]) + g->pos.hand[s] <= MORRIS_PIECES);
            }
        }
        CHECK(morris_result(&g->pos) >= 0);
        if (plies > 8 && plies <= MORRIS_HIST) {   /* (Undo back to the eighth move: as it was) */
            while (g->moves > 7) {
                CHECK(morris_undo(g));
            }
            CHECK(!memcmp(&g->pos, &before->pos, sizeof(g->pos)));
        }
    }
    free(g);
    free(before);

    /* the levels: Medium beats Easy, Hard beats Medium (each side in turn) */
    for (int pair = 0; pair < 2; pair++) {
        const morris_level_t weak = pair ? MORRIS_MEDIUM : MORRIS_EASY, strong = weak + 1;
        int won = 0, lost = 0;
        for (int k = 0; k < 6; k++) {
            morris_start(&p);
            p.turn = (uint8_t)(k & 1);
            const int strong_side = (k >> 1) & 1;
            int plies = 0;
            while (morris_result(&p) < 0 && plies < 400) {
                morris_move_t mv;
                CHECK(morris_best_move(&p, p.turn == strong_side ? strong : weak, (uint32_t)(k * 7919 + plies + 1),
                                       &mv, NULL));
                morris_apply(&p, &mv);
                plies++;
            }
            const int r = morris_result(&p);
            won += r == strong_side;
            lost += r == !strong_side;
        }
        CHECK(won > lost && won >= 3);
    }
}

/**
 * @brief Peg solitaire's finish, the plain way: every jump tried, nothing remembered or cut.
 * @param[in] pegs  the pegs
 * @return true if one peg can be left in the centre
 */
static bool peg_brute(uint64_t pegs)
{
    if (peg_count(pegs) == 1) {
        return pegs == 1ull << PEG_CENTRE;
    }
    peg_jump_t j[PEG_MAX_JUMPS];
    const int n = peg_jumps(pegs, j);
    for (int i = 0; i < n; i++) {
        if (peg_brute(pegs ^ (1ull << j[i].from | 1ull << j[i].over | 1ull << j[i].to))) {
            return true;
        }
    }
    return false;
}

/**
 * @brief A sine (or several) at notes into a note analysis, for long enough that every note's window is full.
 * @param[out] nt  the analysis
 * @param[in] fs  its rate, Hz
 * @param[in] lo  its lowest note
 * @param[in] hi  its highest
 * @param[in] notes  the notes
 * @param[in] k  how many
 * @param[in] amp  each one's amplitude
 * @param[out] db  the notes' levels afterwards
 */
static void notes_feed(notes_t *nt, float fs, int lo, int hi, const int *notes, int k, float amp, float *db)
{
    notes_init(nt, fs, lo, hi);
    static float x[4800];
    double ph[8] = {0};
    for (int blk = 0; blk < 120; blk++) {               /* 12 to 24 s (C-1's window is about 4 s at 48 kHz) */
        for (int i = 0; i < 4800; i++) {
            double v = 0;
            for (int j = 0; j < k; j++) {
                v += amp * sin(ph[j]);
                ph[j] += 2 * M_PI * note_hz(notes[j]) / fs;
            }
            x[i] = (float)v;
        }
        notes_push(nt, x, 4800);
    }
    notes_levels(nt, db);
}

/**
 * @brief Tools > Note spectrum's sums: a sine at a note reads its level there (across A2 to C8 at 24 kHz, as the
 *        screen reads them, and at the bottom, middle and top of the whole MIDI range at 48 kHz) with the
 *        semitones either side far under it, notes outside the range reading nothing, a C major chord's three notes
 *        found as the notes sounding, the names and frequencies, and silence reading nothing.
 */
static void test_notes(void)
{
    char nm[8];
    note_name(60, nm);
    CHECK(strcmp(nm, "C4") == 0);
    note_name(61, nm);
    CHECK(strcmp(nm, "C#4") == 0);
    note_name(0, nm);
    CHECK(strcmp(nm, "C-1") == 0);
    note_name(127, nm);
    CHECK(strcmp(nm, "G9") == 0);
    CHECK(fabsf(note_hz(69) - 440.0f) < 0.01f && fabsf(note_hz(127) - 12543.85f) < 0.5f && fabsf(note_hz(0) - 8.176f) < 0.01f);

    notes_t *nt = malloc(sizeof(notes_t));
    static float db[NOTE_COUNT];
    /* Note spectrum's range at the speaker's rate (A2 to C8 at 24 kHz), and the whole MIDI range at 48 kHz */
    static const struct { float fs; int lo, hi, n; } ONE[] = {
        {24000, 45, 108, 45}, {24000, 45, 108, 46}, {24000, 45, 108, 57}, {24000, 45, 108, 60}, {24000, 45, 108, 69},
        {24000, 45, 108, 81}, {24000, 45, 108, 100}, {24000, 45, 108, 107}, {24000, 45, 108, 108},
        {48000, 0, 127, 0}, {48000, 0, 127, 69}, {48000, 0, 127, 127},
    };
    for (size_t t = 0; t < sizeof(ONE) / sizeof(ONE[0]); t++) {
        int n = ONE[t].n;
        notes_feed(nt, ONE[t].fs, ONE[t].lo, ONE[t].hi, &n, 1, 16384.0f, db);   /* half scale: -6 dB */
        float lo = n > ONE[t].lo ? db[n - 1] : -200.0f, hi = n < ONE[t].hi ? db[n + 1] : -200.0f;
        CHECKF(fabsf(db[n] + 6.0f) < 1.0f && lo < db[n] - 25.0f && hi < db[n] - 25.0f,
               "note %d: %.1f dB, %.1f below, %.1f above", n, db[n], lo, hi);
        int loud = 0;                                   /* nothing else near it */
        for (int m = 0; m < NOTE_COUNT; m++) {
            loud += m != n && db[m] > db[n] - 20.0f;
        }
        CHECKF(loud == 0, "note %d: %d others within 20 dB", n, loud);
    }

    static const int C4[] = {60};                       /* outside the range: nothing */
    notes_feed(nt, 24000.0f, 45, 108, C4, 1, 16384.0f, db);
    CHECK(db[44] == -200.0f && db[109] == -200.0f);
    static const int CHORD[] = {60, 64, 67};            /* C major: C4 E4 G4 */
    notes_feed(nt, 24000.0f, 45, 108, CHORD, 3, 8000.0f, db);
    int got[8], k = notes_peaks(db, -100.0f, 30.0f, 6.0f, got, 8);
    CHECKF(k == 3 && got[0] == 60 && got[1] == 64 && got[2] == 67, "chord: %d notes, %d %d %d", k, got[0], got[1],
           got[2]);
    k = notes_peaks(db, -100.0f, 30.0f, 6.0f, got, 2);  /* room for two: the loudest two, by pitch */
    CHECK(k == 2 && got[0] < got[1]);
    for (int n = 0; n < NOTE_COUNT; n++) {              /* noise: bumps of 3 dB aren't notes */
        db[n] = -75.0f + (float)((n * 7) % 3) * 1.5f;
    }
    CHECK(notes_peaks(db, -100.0f, 30.0f, 6.0f, got, 8) == 0);

    notes_init(nt, 24000.0f, 45, 108);                  /* silence: nothing sounding */
    static float zero[24000];
    notes_push(nt, zero, 24000);
    notes_levels(nt, db);
    CHECK(notes_peaks(db, -100.0f, 30.0f, 6.0f, got, 8) == 0 && db[0] == -200.0f);
    free(nt);
}

/**
 * @brief Tools > Spectrum analyzer's sums: the FFT against a plain DFT, a full-scale sine reading 0 dB at its
 *        frequency (and the peak found within a few Hz between bins), silence at the floor, the log axis both
 *        ways, the columns taking the loudest bin, the levels and the colour map's ends.
 */
static void test_spectrum(void)
{
    static spec_t s;
    spec_init(&s);
    double maxerr = 0;
    for (int i = 0; i < SPEC_N; i++) {                 /* an odd signal: the FFT against the plain sum */
        s.re[i] = (float)((i * 37 % 101) - 50);
        s.im[i] = (float)((i * 13 % 29) - 14);
    }
    static float r0[SPEC_N], i0[SPEC_N];
    memcpy(r0, s.re, sizeof(r0));
    memcpy(i0, s.im, sizeof(i0));
    spec_fft(&s);
    for (int k = 0; k < SPEC_N; k += 37) {
        double sr = 0, si = 0;
        for (int n = 0; n < SPEC_N; n++) {
            double a = -2 * M_PI * (double)k * n / SPEC_N;
            sr += r0[n] * cos(a) - i0[n] * sin(a);
            si += r0[n] * sin(a) + i0[n] * cos(a);
        }
        double e = fabs(sr - s.re[k]) + fabs(si - s.im[k]);
        maxerr = e > maxerr ? e : maxerr;
    }
    CHECKF(maxerr < 0.5, "FFT off the DFT by %.3f", maxerr);

    const float rate = 24000.0f;
    static int16_t pcm[SPEC_N];
    static float db[SPEC_BINS];
    for (int n = 0; n < SPEC_N; n++) {                 /* bin 100 exactly, full scale */
        pcm[n] = (int16_t)lrintf(32767.0f * sinf(2.0f * (float)M_PI * 100.0f * (float)n / SPEC_N));
    }
    spec_run(&s, pcm, db);
    CHECKF(fabsf(db[100]) < 0.1f && db[90] < -60.0f && db[300] < -60.0f, "sine: %.2f dB, %.1f, %.1f", db[100], db[90],
           db[300]);
    float hz;
    float pk = spec_peak(db, rate, 40.0f, &hz);
    CHECKF(fabsf(hz - 100.0f * rate / SPEC_N) < 1.0f && fabsf(pk) < 0.2f, "peak %.1f Hz %.2f dB", hz, pk);
    float f = 1000.0f;                                  /* between bins: the peak still near 1 kHz */
    for (int n = 0; n < SPEC_N; n++) {
        pcm[n] = (int16_t)lrintf(8000.0f * sinf(2.0f * (float)M_PI * f * (float)n / rate));
    }
    spec_run(&s, pcm, db);
    pk = spec_peak(db, rate, 40.0f, &hz);
    CHECKF(fabsf(hz - f) < 3.0f && pk < -10.0f && pk > -14.5f, "1 kHz read as %.1f Hz %.2f dB", hz, pk);

    memset(pcm, 0, sizeof(pcm));                        /* silence */
    spec_run(&s, pcm, db);
    CHECK(db[0] == -200.0f && db[SPEC_BINS - 1] == -200.0f);

    CHECK(fabsf(spec_col_hz(0, 700, 40, 12000) - 40) < 0.01f && fabsf(spec_col_hz(699, 700, 40, 12000) - 12000) < 1);
    CHECK(fabsf(spec_hz_col(spec_col_hz(321.5f, 700, 40, 12000), 700, 40, 12000) - 321.5f) < 0.01f);

    for (int i = 0; i < SPEC_BINS; i++) {               /* one loud bin: the columns over it show it */
        db[i] = -90.0f;
    }
    db[400] = -10.0f;                                   /* 9375 Hz */
    static float col[700];
    spec_columns(db, rate, 40.0f, 12000.0f, 700, col);
    int c = (int)lrintf(spec_hz_col(400 * rate / SPEC_N, 700, 40, 12000));
    CHECKF(col[c] == -10.0f && col[c - 4] == -90.0f && col[0] == -90.0f, "column %d: %.1f", c, col[c]);
    for (int i = 0; i < SPEC_BINS; i++) {               /* the plan reads the same as working it out each time */
        db[i] = (float)((i * 53) % 97) - 100.0f;
    }
    static spec_col_t plan[700];
    static float col2[700];
    spec_columns(db, rate, 40.0f, 11760.0f, 700, col);
    spec_plan(rate, 40.0f, 11760.0f, 700, plan);
    spec_apply(db, plan, 700, col2);
    CHECK(memcmp(col, col2, sizeof(col)) == 0);

    CHECK(spec_level(-120, -100, -20) == 0 && spec_level(0, -100, -20) == 255 && spec_level(-60, -100, -20) == 128);
    CHECK(spec_heat(0) == 0x000000 && spec_heat(255) == 0xFFFFFF);
    int up = 1;                                         /* brighter all the way up (by the sum of the channels) */
    for (int u = 1; u < 256; u++) {
        uint32_t a = spec_heat((uint8_t)(u - 1)), b = spec_heat((uint8_t)u);
        int sa = (a >> 16) + (a >> 8 & 255) + (a & 255), sb = (b >> 16) + (b >> 8 & 255) + (b & 255);
        up &= sb + 8 >= sa;
    }
    CHECK(up);
}

/**
 * @brief Peg solitaire: the board, the jumps, Undo, the ends, every pattern finishing in the centre by its hints,
 *        and the solver (its symmetries and pagoda cuts) agreeing with a plain search on small positions.
 */
static void test_peg(void)
{
    int holes = 0;
    for (int y = 0; y < PEG_N; y++) {
        for (int x = 0; x < PEG_N; x++) {
            holes += is_peg_hole(x, y);
        }
    }
    CHECK(holes == 33 && !is_peg_hole(0, 0) && is_peg_hole(3, 3));
    peg_t g;
    peg_init(&g, PEG_FULL);
    peg_jump_t j[PEG_MAX_JUMPS];
    CHECK(peg_count(g.pegs) == 32 && peg_jumps(g.pegs, j) == 4 && peg_result(g.pegs) < 0);
    CHECK(!peg_jump(&g, 3 * PEG_N + 2, 3 * PEG_N + 4));    /* (not two away into the centre: one) */
    CHECK(peg_jump(&g, 3 * PEG_N + 1, PEG_CENTRE) && peg_count(g.pegs) == 31 && !(g.pegs >> (3 * PEG_N + 2) & 1));
    CHECK(peg_undo(&g) && g.pegs == peg_board_pegs(PEG_FULL) && !peg_undo(&g));
    CHECK(peg_result(1ull << PEG_CENTRE) == 0 && peg_result(1ull << 2) == 1 &&
          peg_result(1ull << 2 | 1ull << 4) == 2);

    /* every pattern: a way to the centre, found again by following the hints jump by jump */
    for (int b = 0; b < PEG_BOARDS; b++) {
        peg_init(&g, (peg_board_t)b);
        int steps = 0;
        while (peg_result(g.pegs) < 0 && steps < 40) {
            peg_jump_t first;
            const int r = peg_solve(g.pegs, 400000, &first, NULL);
            CHECK(r == 1);
            if (r != 1) {
                break;
            }
            CHECK(peg_jump(&g, first.from, first.to));
            steps++;
        }
        CHECK(peg_result(g.pegs) == 0 && g.moves == peg_count(peg_board_pegs((peg_board_t)b)) - 1);
        CHECK(peg_undo(&g) && peg_count(g.pegs) == 2);
    }

    /* the solver against a plain search: random small positions */
    uint32_t seed = 77;
    int agree = 0, ways = 0;
    for (int k = 0; k < 400; k++) {
        uint64_t pegs = 0;
        const int n = 3 + k % 6;
        while (peg_count(pegs) < n) {
            seed = seed * 1103515245u + 12345u;
            const int x = (int)(seed >> 16) % PEG_N, y = (int)(seed >> 8) % PEG_N;
            if (is_peg_hole(x, y)) {
                pegs |= 1ull << (y * PEG_N + x);
            }
        }
        if (k % 2) {                            /* (half of them: played back from the centre, so many can finish) */
            pegs = 1ull << PEG_CENTRE;
            for (int s = 0; s < n - 1; s++) {   /* (a jump backwards is one forward among the empty holes) */
                peg_jump_t all[PEG_MAX_JUMPS];
                const int c = peg_jumps((peg_board_pegs(PEG_FULL) | 1ull << PEG_CENTRE) & ~pegs, all);
                if (!c) {
                    break;
                }
                seed = seed * 1103515245u + 12345u;
                const peg_jump_t r = all[(seed >> 16) % (uint32_t)c];
                pegs ^= 1ull << r.from | 1ull << r.over | 1ull << r.to;
            }
        }
        peg_jump_t first;
        const int r = peg_solve(pegs, 0, &first, NULL);
        const bool brute = peg_brute(pegs);
        agree += (r == 1) == brute;
        ways += brute;
        if (r == 1 && peg_count(pegs) > 1) {
            CHECK(peg_brute(pegs ^ (1ull << first.from | 1ull << first.over | 1ull << first.to)));
        }
    }
    CHECK(agree == 400 && ways > 50);
}

/**
 * @brief Mancala (mancala_core.c): sowing (the other store skipped), another turn, a capture, the end's sweep,
 *        Undo, the seeds always adding up; the board's player takes another turn and a capture, and each level
 *        beats the one below.
 */
static void test_mancala(void)
{
    mancala_t g;
    mancala_sow_t sow;
    mancala_init(&g, 0, MANCALA_KALAH4);
    CHECK(mancala_turn(&g) == 0 && mancala_result(&g) == -1 && mancala_total(&g) == 48 && g.pos.pit[6] == 0);
    CHECK(!is_mancala_playable(&g, 7) && !is_mancala_playable(&g, 6) && !mancala_play(&g, 13, NULL));
    /* pit 2's four seeds: 3, 4, 5 and the store: another turn */
    CHECK(mancala_play(&g, 2, &sow) && sow.n == 4 && sow.path[3] == 6 && sow.again && mancala_turn(&g) == 0);
    CHECK(g.pos.pit[2] == 0 && g.pos.pit[6] == 1 && g.pos.pit[5] == 5 && g.last == 2);
    /* pit 5's five seeds: the store, then 7..10; the turn passes */
    CHECK(mancala_play(&g, 5, &sow) && !sow.again && sow.path[0] == 6 && sow.path[4] == 10 && mancala_turn(&g) == 1);
    CHECK(mancala_undo(&g) && mancala_turn(&g) == 0 && g.pos.pit[5] == 5 && mancala_undo(&g) && g.pos.pit[2] == 4);
    CHECK(!mancala_undo(&g) && g.moves == 0);
    /* a big pit goes round, skipping the other store */
    mancala_init(&g, 0, MANCALA_KALAH4);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[0] = 20;
    g.pos.pit[9] = 28;
    CHECK(mancala_play(&g, 0, &sow) && sow.n == 20 && mancala_total(&g) == 48);
    for (int i = 0; i < sow.n; i++) {
        CHECK(sow.path[i] != 13);
    }
    CHECK(g.pos.pit[13] == 0 && g.pos.pit[0] == 1);         /* (13 pits a round: 20 seeds reach pit 0 again) */
    /* a capture: the last seed in empty pit 3, pit 9 opposite holds 5 */
    mancala_init(&g, 0, MANCALA_KALAH4);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[1] = 2;
    g.pos.pit[0] = 1;
    g.pos.pit[9] = 5;
    g.pos.pit[11] = 3;
    g.pos.pit[6] = 10;
    g.pos.pit[13] = 27;
    CHECK(mancala_total(&g) == 48 && mancala_play(&g, 1, &sow) && sow.took == (1u << 9 | 1u << 3) && sow.captured == 6);
    CHECK(g.pos.pit[3] == 0 && g.pos.pit[9] == 0 && g.pos.pit[6] == 16 && mancala_turn(&g) == 1 && !sow.ended);
    /* the end: player 1's last seeds sown, its row empty: player 0's row swept into its store */
    mancala_init(&g, 1, MANCALA_KALAH4);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[12] = 1;
    g.pos.pit[2] = 3;
    g.pos.pit[6] = 20;
    g.pos.pit[13] = 24;
    CHECK(mancala_play(&g, 12, &sow) && sow.ended && g.pos.pit[13] == 25 && g.pos.pit[6] == 23);
    CHECK(mancala_result(&g) == 1 && !is_mancala_playable(&g, 2) && mancala_best_move(&g, MANCALA_HARD, 1, NULL) == -1);
    /* the board's player: takes another turn at the start (pit 2), and a capture worth more than anything else */
    for (int lv = MANCALA_MEDIUM; lv <= MANCALA_HARD; lv++) {
        mancala_init(&g, 0, MANCALA_KALAH4);
        const int m = mancala_best_move(&g, (mancala_level_t)lv, 5, NULL);
        CHECK(m == 2 || m == 5 || m == 4);                /* (2 plays again; strong players often open 2 or 5) */
        mancala_init(&g, 0, MANCALA_KALAH4);
        memset(g.pos.pit, 0, sizeof(g.pos.pit));
        g.pos.pit[0] = 1;
        g.pos.pit[4] = 1;
        g.pos.pit[11] = 12;
        g.pos.pit[7] = 1;
        g.pos.pit[6] = 16;
        g.pos.pit[13] = 17;
        CHECK(mancala_total(&g) == 48 && mancala_best_move(&g, (mancala_level_t)lv, 5, NULL) == 0);   /* takes 13 */
    }
    /* the levels: each beats the one below (each beginning half the games); the seeds always add up */
    int med = 0, hard = 0, games = 0, bad = 0;
    uint32_t most = 0;
    for (uint32_t s = 1; s <= 10; s++) {
        for (int first = 0; first < 2; first++) {
            int r = mancala_match(MANCALA_KALAH4, MANCALA_MEDIUM, MANCALA_EASY, first, s, NULL);
            med += r == 0;
            bad += r == -2;
            uint32_t n = 0;
            r = mancala_match(MANCALA_KALAH4, MANCALA_HARD, MANCALA_MEDIUM, first, s, &n);
            hard += r == 0;
            bad += r == -2;
            most = n > most ? n : most;
            games++;
        }
    }
    printf("      mancala: Medium beat Easy %d of %d, Hard beat Medium %d of %d, most positions a move %u\n", med,
           games, hard, games, (unsigned)most);
    CHECK(bad == 0 && med * 4 >= games * 3 && hard * 3 >= games * 2);
    /* Kalah 6: 72 seeds */
    mancala_init(&g, 0, MANCALA_KALAH6);
    CHECK(mancala_seeds(&g) == 72 && mancala_total(&g) == 72 && g.pos.pit[0] == 6);
    CHECK(mancala_play(&g, 0, &sow) && sow.n == 6 && sow.path[5] == 6 && sow.again);
    /* the empty capture: the last seed in an empty pit of yours, nothing opposite: it alone goes to the store */
    for (int rule = MANCALA_KALAH4; rule <= MANCALA_KALAH_EMPTY; rule += 2) {
        mancala_init(&g, 0, (mancala_rule_t)rule);
        memset(g.pos.pit, 0, sizeof(g.pos.pit));
        g.pos.pit[1] = 2;
        g.pos.pit[0] = 1;
        g.pos.pit[11] = 3;
        g.pos.pit[6] = 20;
        g.pos.pit[13] = 22;
        CHECK(mancala_play(&g, 1, &sow));
        if (rule == MANCALA_KALAH_EMPTY) {
            CHECK(sow.took == (1u << 3 | 1u << 9) && sow.captured == 1 && g.pos.pit[3] == 0 && g.pos.pit[6] == 21);
        } else {
            CHECK(sow.took == 0 && g.pos.pit[3] == 1 && g.pos.pit[6] == 20);
        }
    }
    /* Oware: no store sown into, nobody plays again */
    mancala_init(&g, 0, MANCALA_OWARE);
    CHECK(mancala_play(&g, 2, &sow) && sow.path[3] == 7 && !sow.again && mancala_turn(&g) == 1 && g.pos.pit[6] == 0);
    /* a capture: the last seed makes 2 in pit 9, pit 8 holds 3 and pit 7 holds 2 after the sowing: all three */
    mancala_init(&g, 0, MANCALA_OWARE);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[4] = 4;                           /* sows 5, 7, 8, 9 */
    g.pos.pit[7] = 1;
    g.pos.pit[8] = 2;
    g.pos.pit[9] = 1;
    g.pos.pit[11] = 5;
    g.pos.pit[0] = 34;
    CHECK(mancala_total(&g) == 47 && mancala_play(&g, 4, &sow));
    CHECK(sow.took == (1u << 7 | 1u << 8 | 1u << 9) && sow.captured == 7 && g.pos.pit[6] == 7 && g.pos.pit[11] == 5);
    /* a grand slam takes nothing: the same, pit 11 empty */
    mancala_init(&g, 0, MANCALA_OWARE);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[4] = 4;
    g.pos.pit[7] = 1;
    g.pos.pit[8] = 2;
    g.pos.pit[9] = 1;
    g.pos.pit[0] = 39;
    CHECK(mancala_play(&g, 4, &sow) && sow.took == 0 && g.pos.pit[6] == 0 && g.pos.pit[9] == 2);
    /* 12 or more skip the pit sown from */
    mancala_init(&g, 0, MANCALA_OWARE);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[0] = 12;
    g.pos.pit[10] = 36;
    CHECK(mancala_play(&g, 0, &sow) && g.pos.pit[0] == 0 && g.pos.pit[1] == 2 && sow.path[11] == 1);
    for (int i = 0; i < sow.n; i++) {
        CHECK(sow.path[i] != 0 && sow.path[i] != 6 && sow.path[i] != 13);
    }
    /* the other row empty: only a move that feeds it */
    mancala_init(&g, 0, MANCALA_OWARE);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[0] = 2;
    g.pos.pit[4] = 2;
    g.pos.pit[6] = 20;
    g.pos.pit[13] = 24;
    CHECK(!is_mancala_playable(&g, 0) && is_mancala_playable(&g, 4) && mancala_result(&g) == -1);
    /* ... and none feeds it: the game ends, the mover takes its row */
    g.pos.pit[4] = 1;
    CHECK(mancala_result(&g) >= 0 && !is_mancala_playable(&g, 4) && mancala_best_move(&g, MANCALA_HARD, 1, NULL) == -1);
    mancala_init(&g, 1, MANCALA_OWARE);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[12] = 1;                          /* player 2 sows its last seed into player 1's row */
    g.pos.pit[1] = 1;
    g.pos.pit[6] = 20;
    g.pos.pit[13] = 22;
    g.pos.pit[2] = 4;
    CHECK(mancala_play(&g, 12, &sow) && !sow.ended && mancala_turn(&g) == 0 && is_mancala_playable(&g, 2) &&
          !is_mancala_playable(&g, 0) && !is_mancala_playable(&g, 1));
    /* more than half captured ends it */
    mancala_init(&g, 0, MANCALA_OWARE);
    memset(g.pos.pit, 0, sizeof(g.pos.pit));
    g.pos.pit[5] = 1;
    g.pos.pit[7] = 1;
    g.pos.pit[8] = 3;
    g.pos.pit[6] = 24;
    g.pos.pit[13] = 19;
    CHECK(mancala_total(&g) == 48 && mancala_play(&g, 5, &sow) && sow.captured == 2 && sow.ended && mancala_result(&g) == 0);
    /* the other rules: the board's levels in order, the seeds adding up */
    for (int rule = MANCALA_KALAH6; rule < MANCALA_RULES; rule++) {
        int m = 0, h = 0, bad2 = 0;
        for (uint32_t sd = 1; sd <= 3; sd++) {
            for (int first = 0; first < 2; first++) {
                int r = mancala_match((mancala_rule_t)rule, MANCALA_MEDIUM, MANCALA_EASY, first, sd, NULL);
                m += r == 0;
                bad2 += r == -2;
                r = mancala_match((mancala_rule_t)rule, MANCALA_HARD, MANCALA_MEDIUM, first, sd, NULL);
                h += r == 0;
                bad2 += r == -2;
            }
        }
        printf("      mancala rule %d: Medium beat Easy %d of 6, Hard beat Medium %d of 6\n", rule, m, h);
        CHECK(bad2 == 0 && m >= 4 && h >= 4);
    }
}

/**
 * @brief The snake screen saver (saver_snake_core.c): from many seeds the snake eats until it fills the grid, never
 *        running into itself; the fruit always on an empty cell; each segment linked to the next; the same seed the
 *        same game. Prints the steps a game takes.
 */
static void test_snake(void)
{
    uint32_t most = 0, least = 0xFFFFFFFFu, total = 0;
    bool ok_all = true;
    for (uint32_t seed = 1; seed <= 30; seed++) {
        CHECK(snake_start(seed * 2654435761u));
        CHECK(snake_len() == SNAKE_START);
        uint32_t steps = 0;
        bool ok = true;
        int fx, fy;
        while (ok && snake_len() < SNAKE_CELLS && steps < 2000000) {
            snake_fruit(&fx, &fy);
            ok = fx >= 0 && !snake_at(fx, fy, NULL, NULL);          /* the fruit on an empty cell */
            const int len = snake_len(), ev = snake_step();
            steps++;
            ok = ok && (ev & SNAKE_MOVED) && snake_len() == len + ((ev & SNAKE_ATE) ? 1 : 0);
            int hx, hy, nx, ny;
            snake_cell(0, &hx, &hy);
            snake_cell(1, &nx, &ny);
            ok = ok && abs(hx - nx) + abs(hy - ny) == 1 && snake_at(hx, hy, NULL, NULL) == 2;
            if (steps % 97 == 0) {                                  /* the body: each segment linked to the next */
                int cells = 0;
                for (int y = 0; y < SNAKE_N; y++) {
                    for (int x = 0; x < SNAKE_N; x++) {
                        cells += snake_at(x, y, NULL, NULL) != 0;
                    }
                }
                ok = ok && cells == snake_len();
                for (int i = 0; ok && i + 1 < snake_len(); i++) {
                    int ax, ay, bx, by, links;
                    snake_cell(i, &ax, &ay);
                    snake_cell(i + 1, &bx, &by);
                    const int d = bx > ax ? 0 : by > ay ? 1 : bx < ax ? 2 : 3;
                    snake_at(ax, ay, NULL, &links);
                    ok = abs(ax - bx) + abs(ay - by) == 1 && (links >> d & 1);
                }
            }
        }
        snake_fruit(&fx, &fy);
        CHECKF(ok && snake_len() == SNAKE_CELLS && fx < 0 && snake_step() == 0, "snake: seed %u, %u steps, length %d",
               seed, steps, snake_len());
        ok_all = ok_all && ok;
        most = steps > most ? steps : most;
        least = steps < least ? steps : least;
        total += steps;
    }
    printf("      snake: %d cells filled in %u to %u steps (%u on average)\n", SNAKE_CELLS, least, most, total / 30);
    /* the same seed: the same game */
    int a[50], b[50];
    for (int run = 0; run < 2; run++) {
        snake_start(42);
        for (int i = 0; i < 50 * 37; i++) {
            snake_step();
            if (i % 37 == 0) {
                int x, y;
                snake_cell(0, &x, &y);
                (run ? b : a)[i / 37] = y * SNAKE_N + x;
            }
        }
    }
    CHECK(ok_all && !memcmp(a, b, sizeof(a)));
    snake_free();
    CHECK(snake_step() == 0 && snake_at(0, 0, NULL, NULL) == 0);
}

/**
 * @brief The hourglass (the screen saver, saver_hourglass_core.c): the glass is symmetric about the neck, 3 cells
 *        wide there, its walls never shallower than 45 degrees; the sand starts in the top bulb and drains through
 *        the neck, no grain made or lost, until none is left above it and none moves; the changes listed are
 *        the cells that changed; turned over, all of it is in the top bulb again; the same seed, the same run.
 */
static void test_hourglass(void)
{
    bool walls = hourglass_half_width(HG_MID) == HG_NECK_W && hourglass_half_width(HG_TOP - 1) < 0
                 && hourglass_half_width(HG_BOTTOM + 1) < 0;
    for (int y = HG_TOP; y < HG_BOTTOM; y++) {
        walls &= abs(hourglass_half_width(y) - hourglass_half_width(y + 1)) <= 1
                 && hourglass_half_width(y) == hourglass_half_width(2 * HG_MID - y);
    }
    CHECK(walls);
    CHECK(hourglass_start(7));
    const int grains = hourglass_grains();
    CHECK(grains > 2000 && hourglass_above() == grains);
    static uint8_t before[HG_N * HG_N];
    uint32_t sum = 0, steps = 0, drained = 0;
    for (int turn = 0; turn < 2; turn++) {
        bool kept = true, listed_ok = true;
        steps = 0;
        int moved;
        do {
            for (int i = 0; i < HG_N * HG_N; i++) {
                before[i] = hourglass_cell(i % HG_N, i / HG_N);
            }
            hourglass_changes_clear();
            moved = hourglass_step();
            steps++;
            int n, count = 0, above = 0, diff = 0;
            const uint16_t *chg = hourglass_changes(&n);
            for (int i = 0; i < HG_N * HG_N; i++) {
                const uint8_t c = hourglass_cell(i % HG_N, i / HG_N);
                count += c != HG_EMPTY && c != HG_GLASS;
                above += c != HG_EMPTY && c != HG_GLASS && i < HG_MID * HG_N;
                diff += c != before[i];
                kept &= (c == HG_GLASS) == (before[i] == HG_GLASS);
            }
            for (int k = 0; k < n; k++) {           /* (each listed cell changed or was left and filled again) */
                listed_ok &= chg[k] < HG_N * HG_N;
            }
            listed_ok &= n >= diff && n <= 2 * moved;
            kept &= count == grains && above == hourglass_above();
        } while ((moved || hourglass_above()) && steps < 6000);
        CHECKF(kept && listed_ok && !hourglass_above() && steps < 6000, "hourglass: turn %d, %u steps", turn, steps);
        drained = steps;
        hourglass_flip();
        CHECK(hourglass_above() == grains);
    }
    printf("      hourglass: %d grains drained in %u steps (%.1f s at %d a second)\n", grains, drained,
           (double)drained / HG_RATE, HG_RATE);
    for (int run = 0; run < 2; run++) {             /* (the same seed, the same run) */
        hourglass_start(11);
        for (int k = 0; k < 300; k++) {
            hourglass_step();
        }
        uint32_t h = 2166136261u;
        for (int i = 0; i < HG_N * HG_N; i++) {
            h = (h ^ hourglass_cell(i % HG_N, i / HG_N)) * 16777619u;
        }
        sum = run ? sum ^ h : h;
    }
    CHECK(sum == 0);
    hourglass_free();
    CHECK(hourglass_grains() == 0 && hourglass_cell(0, 0) == HG_GLASS && hourglass_step() == 0);
}

static int16_t viz_pcm[VIZ_FFT];            /**< viz_feed()'s latest samples */

/**
 * @brief Sound into the music visualizer: a sine (or a burst of bass, or silence), fed and stepped a 40 ms frame
 *        at a time at 24 kHz.
 * @param[in] amp  the sine's amplitude
 * @param[in] hz  its frequency, Hz
 * @param[in] frames  frames fed
 * @param[in] burst_every  frames: the sine sounds only the first 3 of each this many (0: always)
 * @param[in,out] ph  the sine's phase, kept between calls
 * @return the beats found
 */
static int viz_feed(float amp, float hz, int frames, int burst_every, double *ph)
{
    int16_t *pcm = viz_pcm;
    int beats = 0;
    for (int f = 0; f < frames; f++) {
        const bool on = !burst_every || f % burst_every < 3;
        memmove(pcm, pcm + 960, (VIZ_FFT - 960) * sizeof(int16_t));
        for (int i = VIZ_FFT - 960; i < VIZ_FFT; i++) {
            pcm[i] = (int16_t)(on ? amp * sin(*ph) : 0);
            *ph += 2 * M_PI * hz / 24000.0;
        }
        viz_sound(pcm, 24000.0f, 40);
        beats += is_viz_beat();
        viz_step(40);
    }
    return beats;
}

/**
 * @brief The music visualizer (the screen saver, saver_viz_core.c): it starts black; silence draws a calm shape
 *        and finds no beats; the waveform's scale follows the music (loud and quiet sines both fill it), but not
 *        silence's hiss; a bass burst each half second is a beat each time, a steady bass only once; a tone shows
 *        in its band; every look draws something and fades when the sound stops being drawn; the frame is the
 *        picture scaled up; the same seed and sound, the same picture.
 */
static void test_viz(void)
{
    static const uint32_t COLOURS[VIZ_COLOURS] = {0x58C4DD, 0x5CD0B3, 0x83C167, 0xE8C11C, 0xF0AC5F, 0xFC6255, 0xD147BD};
    CHECK(viz_start(5, COLOURS));
    bool black = true;
    for (int y = 0; y < VIZ_W; y += 7) {
        for (int x = 0; x < VIZ_W; x += 7) {
            black &= viz_pixel(x, y) == 0;
        }
    }
    CHECK(black);
    double ph = 0;
    CHECK(viz_feed(0, 100, 50, 0, &ph) == 0);       /* silence: no beats, a flat shape drawn */
    int lit = 0;
    for (int y = 0; y < VIZ_W; y++) {
        for (int x = 0; x < VIZ_W; x++) {
            lit += viz_pixel(x, y) != 0;
        }
    }
    CHECKF(lit > 500, "viz: %d pixels lit in silence", lit);
    CHECK(viz_wave_peak() == 0);
    viz_feed(20000, 300, 20, 0, &ph);               /* loud */
    CHECKF(viz_wave_peak() > 0.9f, "viz: loud sine's peak %.2f", viz_wave_peak());
    viz_feed(1500, 300, 120, 0, &ph);               /* quieter, after a while: filling it again */
    CHECKF(viz_wave_peak() > 0.85f, "viz: quiet sine's peak %.2f", viz_wave_peak());
    viz_feed(40, 300, 120, 0, &ph);                 /* hiss: small */
    CHECKF(viz_wave_peak() < 0.15f, "viz: hiss's peak %.2f", viz_wave_peak());

    CHECK(viz_start(5, COLOURS));                   /* beats: a bass burst each 0.48 s, 10 s */
    int beats = viz_feed(12000, 90, 250, 12, &ph);
    CHECKF(beats >= 19 && beats <= 21, "viz: %d beats of 21 bursts", beats);
    CHECK(viz_start(5, COLOURS));
    beats = viz_feed(12000, 90, 250, 0, &ph);       /* a steady bass: its start only */
    CHECKF(beats == 1, "viz: %d beats in a steady bass", beats);
    viz_feed(12000, 1000, 10, 0, &ph);              /* a 1 kHz tone: its band tops the rest */
    int top = 0;
    for (int b = 1; b < VIZ_BANDS; b++) {
        top = viz_band(b) > viz_band(top) ? b : top;
    }
    const float b_hz = 60.0f * powf(8000.0f / 60.0f, (top + 0.5f) / VIZ_BANDS);
    CHECKF(b_hz > 800 && b_hz < 1250 && viz_band(top) > 0.9f, "viz: 1 kHz in the band at %.0f Hz", b_hz);

    for (int p = 0; p < VIZ_PRESETS; p++) {         /* each look draws, and its trails fade */
        CHECK(viz_start(9, COLOURS));
        viz_preset_set(p);
        viz_feed(8000, 220, 25, 0, &ph);
        uint32_t lit_sum = 0;
        for (int y = 0; y < VIZ_W; y += 2) {
            for (int x = 0; x < VIZ_W; x += 2) {
                lit_sum += (viz_pixel(x, y) >> 8) & 0xFF;
            }
        }
        viz_feed(0, 220, 0, 0, &ph);
        CHECKF(lit_sum > 20000 && viz_preset() == p, "viz: look %d lit %u", p, (unsigned)lit_sum);
    }
    static uint16_t frame[VIZ_SCREEN * VIZ_SCREEN];
    viz_frame(frame);
    bool scaled = true;
    for (int y = 0; y < VIZ_W; y += 3) {
        for (int x = 0; x < VIZ_W; x += 5) {
            const uint32_t p = viz_pixel(x, y);
            const uint16_t c = (uint16_t)(((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x1F));
            scaled &= frame[VIZ_SCALE * y * VIZ_SCREEN + VIZ_SCALE * x] == c &&
                      frame[(VIZ_SCALE * y + VIZ_SCALE - 1) * VIZ_SCREEN + VIZ_SCALE * x + VIZ_SCALE - 1] == c;
        }
    }
    CHECK(scaled);
    uint32_t sig[2];                                /* the same seed and sound, the same picture */
    for (int k = 0; k < 2; k++) {
        CHECK(viz_start(77, COLOURS));
        memset(viz_pcm, 0, sizeof(viz_pcm));
        ph = 0;
        viz_feed(9000, 140, 60, 8, &ph);
        sig[k] = 0;
        for (int y = 0; y < VIZ_W; y++) {
            for (int x = 0; x < VIZ_W; x++) {
                sig[k] = sig[k] * 31 + viz_pixel(x, y);
            }
        }
    }
    CHECK(sig[0] == sig[1]);
    viz_free();
}

/**
 * @brief The Galton board (the screen saver, saver_galton_core.c): the bins fill as a binomial would (over 20
 *        runs: mean the middle bin, variance near GT_ROWS / 4), every ball stays between the walls and settles
 *        in its bin's place, the bins count them all; then the floor opens, they all fall out and a new run
 *        starts; the bell curve is highest in the middle and symmetric; the same seed, the same run.
 */
static void test_galton(void)
{
    double m1 = 0, m2 = 0;
    long total = 0;
    bool inside = true, placed = true, counted = true, cycle = true;
    for (uint32_t seed = 1; seed <= 20; seed++) {
        CHECK(galton_start(seed));
        int ev = 0, steps = 0;
        while (!(ev & GT_EV_OPEN) && steps < 20000) {
            ev = galton_step();
            steps++;
            int n;
            const gt_ball_t *b = galton_balls(&n);
            for (int i = 0; i < n; i++) {
                inside &= b[i].x >= GT_CX - GT_HALF && b[i].x <= GT_CX + GT_HALF && b[i].y <= GT_FLOOR;
            }
        }
        int n, sum = 0;
        const gt_ball_t *b = galton_balls(&n);
        for (int i = 0; i < n; i++) {               /* (before it opened: each in its place) */
            float sx, sy;
            galton_slot(b[i].bin, b[i].slot, &sx, &sy);
            placed &= b[i].where == GT_FALLING && b[i].bin >= 0 && fabsf(b[i].x - sx) < 1 && b[i].y <= sy + 40;
        }
        for (int k = 0; k < GT_BINS; k++) {
            const int c = galton_bin_count(k);
            sum += c;
            m1 += (double)c * (k - GT_BINS / 2);
            m2 += (double)c * (k - GT_BINS / 2) * (k - GT_BINS / 2);
        }
        total += sum;
        counted &= sum == n && n > GT_BALLS * 3 / 4;
        steps = 0;
        while (!(ev & GT_EV_RESTART) && steps < 2000) {
            ev = galton_step();
            steps++;
        }
        galton_balls(&n);
        cycle &= (ev & GT_EV_RESTART) && n == 0;
    }
    const double mean = m1 / (double)total, var = m2 / (double)total - mean * mean;
    printf("      galton: %ld balls, mean %+.3f bins, variance %.3f (binomial %.2f)\n", total, mean, var,
           GT_ROWS / 4.0);
    CHECKF(fabs(mean) < 0.15 && fabs(var - GT_ROWS / 4.0) < 0.4, "galton: mean %.3f variance %.3f", mean, var);
    CHECK(inside && placed && counted && cycle);
    CHECK(galton_expected(GT_CX) > galton_expected(GT_CX + GT_GAP)
          && fabsf(galton_expected(GT_CX - 100) - galton_expected(GT_CX + 100)) < 1e-3f
          && galton_expected(GT_CX + GT_HALF) < 3);
    float sig[2];
    for (int run = 0; run < 2; run++) {             /* (the same seed, the same run) */
        galton_start(5);
        for (int k = 0; k < 500; k++) {
            galton_step();
        }
        int n;
        const gt_ball_t *b = galton_balls(&n);
        sig[run] = 0;
        for (int i = 0; i < n; i++) {
            sig[run] += b[i].x * (float)(i + 1) + b[i].y;
        }
    }
    CHECK(sig[0] == sig[1]);
    galton_free();
    int n;
    galton_balls(&n);
    CHECK(n == 0 && galton_step() == 0);
}

/**
 * @brief The 3D maze (the screen saver): each maze is perfect (every cell reached, one way between any two:
 *        as many passages as cells less one), walled all round; the exit is the dead end farthest from the
 *        start, its wall the only glowing one; the right-hand walk steps between neighbouring open cells and
 *        always reaches it (within three hours), then fades out and in on a new maze; the panel texture is
 *        sound (known materials, all used, seams round its edges); every pixel is painted; a seed makes the
 *        same maze.
 */
static void test_maze3d(void)
{
    static uint16_t px[720 * 720];
    maze3d_colours_t c;
    memset(&c, 0, sizeof(c));
    for (int s = 0; s < MAZE3D_SHADES; s++) {
        for (int m = 0; m < MAZE3D_MATS; m++) {
            c.wall[0][s][m] = 1;
            c.wall[1][s][m] = 2;
            c.exit[s][m] = 4;
        }
    }
    c.sky_top = c.sky_mid = 5;
    c.star = 0xFFFF;
    c.planet = c.planet_band = c.air = 0x07E0;
    int mats[MAZE3D_MATS] = {0};                        /* the panel texture: only known materials, all used */
    for (int u = 0; u < MAZE3D_TEX; u++) {
        for (int v = 0; v < MAZE3D_TEX; v++) {
            const int m = maze3d_texel(u, v);
            CHECK(m >= 0 && m < MAZE3D_MATS);
            mats[m < 0 || m >= MAZE3D_MATS ? 0 : m]++;
        }
        /* its edges all seam (the drawing wraps the texture's rows, so the first and last must match) */
        CHECK(maze3d_texel(u, 0) == MAZE3D_SEAM && maze3d_texel(u, MAZE3D_TEX - 1) == MAZE3D_SEAM);
        CHECK(maze3d_texel(0, u) == MAZE3D_SEAM && maze3d_texel(MAZE3D_TEX - 1, u) == MAZE3D_SEAM);
    }
    for (int m = 0; m < MAZE3D_MATS; m++) {
        CHECK(mats[m] > 0);
    }
    c.floor_mid = c.floor_bottom = 6;
    for (uint32_t seed = 1; seed <= 40; seed++) {
        maze3d_start(seed * 2654435761u);
        const int n = maze3d_cells(), m = MAZE3D_MAP(n);
        CHECK(n >= MAZE3D_MIN && n <= MAZE3D_MAX);
        int passages = 0, exits = 0;
        for (int y = 0; y < m; y++) {
            for (int x = 0; x < m; x++) {
                const int b = maze3d_block(x, y);
                if (x == 0 || y == 0 || x == m - 1 || y == m - 1) {
                    CHECK(b != MAZE3D_OPEN);            /* (walled all round) */
                }
                if (x % 2 == 0 && y % 2 == 0) {
                    CHECK(b == MAZE3D_WALL);            /* (the posts between) */
                }
                if (x % 2 == 1 && y % 2 == 1) {
                    CHECK(b == MAZE3D_OPEN);            /* (every cell) */
                }
                passages += (x + y) % 2 == 1 && b == MAZE3D_OPEN;
                exits += b == MAZE3D_EXIT;
            }
        }
        CHECK(passages == n * n - 1 && exits == 1);
        /* every cell reached from the start; the exit the farthest dead end */
        int sx, sy, ex, ey;
        maze3d_ends(&sx, &sy, &ex, &ey);
        int dist[MAZE3D_MAX * MAZE3D_MAX], queue[MAZE3D_MAX * MAZE3D_MAX], head = 0, tail = 0;
        static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
        for (int i = 0; i < n * n; i++) {
            dist[i] = -1;
        }
        dist[sy * n + sx] = 0;
        queue[tail++] = sy * n + sx;
        int far_dead = -1;
        while (head < tail) {
            const int cc = queue[head++], cx = cc % n, cy = cc / n;
            int open = 0;
            for (int d = 0; d < 4; d++) {
                if (maze3d_block(2 * cx + 1 + DX[d], 2 * cy + 1 + DY[d]) == MAZE3D_OPEN) {
                    open++;
                    const int nc = (cy + DY[d]) * n + cx + DX[d];
                    if (dist[nc] < 0) {
                        dist[nc] = dist[cc] + 1;
                        queue[tail++] = nc;
                    }
                }
            }
            if (open == 1 && cc != sy * n + sx && (far_dead < 0 || dist[cc] > far_dead)) {
                far_dead = dist[cc];
            }
        }
        CHECK(tail == n * n && dist[ey * n + ex] == far_dead);
        bool by_exit = false;                           /* (the glowing wall is the exit cell's) */
        for (int d = 0; d < 4; d++) {
            by_exit = by_exit || maze3d_block(2 * ex + 1 + DX[d], 2 * ey + 1 + DY[d]) == MAZE3D_EXIT;
        }
        CHECK(by_exit);
        /* the walk: from cell to neighbouring open cell, to the exit, within 10 minutes; the fades */
        CHECK(maze3d_bright() == 0);
        int wx = sx, wy = sy, ms = 0, peak = 0, space_ms = 0;
        bool steps_ok = true, at_exit = false, opened = false, space_before_exit = false, space_drawn = false;
        while (!maze3d_done() && ms < 3 * 3600000) {
            maze3d_step(40);
            ms += 40;
            int x, y;
            maze3d_walker(&x, &y);
            if (maze3d_done()) {
                break;
            }
            if (x != wx || y != wy) {
                const int dx = x - wx, dy = y - wy;
                bool ok = (dx * dx + dy * dy) == 1;
                for (int d = 0; d < 4 && ok; d++) {
                    if (DX[d] == dx && DY[d] == dy) {
                        ok = maze3d_block(2 * wx + 1 + dx, 2 * wy + 1 + dy) == MAZE3D_OPEN;
                    }
                }
                steps_ok = steps_ok && ok;
                wx = x;
                wy = y;
            }
            if (!at_exit && x == ex && y == ey) {         /* the trail so far: on open blocks, the start and */
                int cells = 0;                              /* every cell the walk went through */
                bool trail_ok = maze3d_trail(2 * sx + 1, 2 * sy + 1) != 0;
                for (int by = 0; by < MAZE3D_MAP(n); by++) {
                    for (int bx = 0; bx < MAZE3D_MAP(n); bx++) {
                        const int t = maze3d_trail(bx, by);
                        trail_ok = trail_ok && (t == 0 || maze3d_block(bx, by) == MAZE3D_OPEN);
                        if (bx % 2 == 0 && by % 2 == 1) {   /* (a passage east-west: only walked that way) */
                            trail_ok = trail_ok && (t & 0xA) == 0;
                        } else if (bx % 2 == 1 && by % 2 == 0) {
                            trail_ok = trail_ok && (t & 0x5) == 0;
                        }
                        cells += bx % 2 == 1 && by % 2 == 1 && t != 0;
                    }
                }
                CHECKF(trail_ok && cells > dist[ey * n + ex], "maze3d trail: seed %u", seed);
            }
            at_exit = at_exit || (x == ex && y == ey);
            peak = maze3d_bright() > peak ? maze3d_bright() : peak;
            /* the exit's doors open, then space for two minutes (its picture: all painted, stars on black) */
            opened = opened || maze3d_doors() >= 1.0f;
            if (is_maze3d_in_space()) {
                space_before_exit = space_before_exit || !opened || !at_exit;
                space_ms += 40;
                if (!space_drawn && seed <= 4 && space_ms >= 60000) {
                    for (int i = 0; i < 720 * 720; i++) {
                        px[i] = 0xBEEF;
                    }
                    maze3d_draw(px, 720, 720, 720, &c);
                    int unpainted = 0, stars = 0, planet = 0;
                    for (int i = 0; i < 720 * 720; i++) {
                        unpainted += px[i] == 0xBEEF;
                        stars += px[i] != 0xBEEF && (px[i] & 0x001F) != 0;   /* (white: blue in it) */
                        planet += px[i] != 0xBEEF && (px[i] & 0x07E0) != 0 && !(px[i] & 0xF81F);   /* (all green) */
                    }
                    CHECKF(unpainted == 0 && stars > 20 && planet > 1000, "maze3d space: seed %u: %d unpainted, %d "
                           "star, %d planet pixels", seed, unpainted, stars, planet);
                    space_drawn = true;
                }
            }
        }
        CHECKF(maze3d_done() == 1 && steps_ok && at_exit && peak == 255, "maze3d: seed %u, %d ms", seed, ms);
        CHECKF(opened && !space_before_exit && space_ms >= (int)MAZE3D_SPACE_MS && !is_maze3d_in_space() &&
               maze3d_doors() == 0, "maze3d: seed %u: doors %d, %d ms in space", seed, opened, space_ms);
        CHECK(maze3d_bright() < 64);                    /* (the next maze fading in) */
        if (seed <= 4) {                                /* every pixel painted, at full and a smaller size */
            for (int i = 0; i < 720 * 720; i++) {
                px[i] = 0xBEEF;
            }
            maze3d_step(5000);
            maze3d_draw(px, 720, 720, 720, &c);
            int unpainted = 0, walls = 0;
            for (int i = 0; i < 720 * 720; i++) {
                unpainted += px[i] == 0xBEEF;
                walls += px[i] >= 1 && px[i] <= 4;
            }
            CHECK(unpainted == 0 && walls > 720 * 20);
            maze3d_draw(px, 720, 300, 200, &c);
            CHECK(px[199 * 720 + 299] != 0xBEEF && px[200 * 720 + 300] != 0xBEEF);
        }
    }
    /* the same seed: the same maze */
    uint8_t a[MAZE3D_MAP_MAX * MAZE3D_MAP_MAX];
    maze3d_start(99);
    for (int i = 0; i < MAZE3D_MAP_MAX * MAZE3D_MAP_MAX; i++) {
        a[i] = (uint8_t)maze3d_block(i % MAZE3D_MAP_MAX, i / MAZE3D_MAP_MAX);
    }
    /* the shortcut (devctl "saver 30 exit"): straight to the exit, one open step at a time, the fewest steps */
    static const int SX[4] = {1, 0, -1, 0}, SY[4] = {0, 1, 0, -1};   /* (east, south, west, north) */
    for (unsigned seed = 1; seed <= 6; seed++) {
        CHECK(maze3d_start(seed * 7919u));
        maze3d_shortcut();
        int sx, sy, ex, ey, x0, y0, steps = 0, ms = 0;
        maze3d_ends(&sx, &sy, &ex, &ey);
        maze3d_walker(&x0, &y0);
        bool open_ok = true;
        while (maze3d_doors() == 0 && ms < 3600000) {
            maze3d_step(40);
            ms += 40;
            int x, y;
            maze3d_walker(&x, &y);
            if (x != x0 || y != y0) {
                const int dx = x - x0, dy = y - y0;
                open_ok &= dx * dx + dy * dy == 1 && maze3d_block(2 * x0 + 1 + dx, 2 * y0 + 1 + dy) == MAZE3D_OPEN;
                steps++;
                x0 = x;
                y0 = y;
            }
        }
        /* (the fewest: a breadth-first search here) */
        const int n = maze3d_cells();
        static int dd[MAZE3D_MAX * MAZE3D_MAX];
        static int q[MAZE3D_MAX * MAZE3D_MAX];
        for (int i = 0; i < n * n; i++) {
            dd[i] = -1;
        }
        int head = 0, tail = 0;
        dd[sy * n + sx] = 0;
        q[tail++] = sy * n + sx;
        while (head < tail) {
            const int cc = q[head++];
            for (int d = 0; d < 4; d++) {
                const int x = cc % n + SX[d], y = cc / n + SY[d];
                if (maze3d_block(2 * (cc % n) + 1 + SX[d], 2 * (cc / n) + 1 + SY[d]) == MAZE3D_OPEN && dd[y * n + x] < 0) {
                    dd[y * n + x] = dd[cc] + 1;
                    q[tail++] = y * n + x;
                }
            }
        }
        CHECKF(open_ok && x0 == ex && y0 == ey && steps == dd[ey * n + ex], "maze3d shortcut: seed %u: %d steps, "
               "the fewest %d", seed, steps, dd[ey * n + ex]);
    }
    /* the lamps over 40 s of one maze (a look each 100 ms): most steady, a few dead (always dark), some faulty
     * (sometimes off, dim or on) */
    CHECK(maze3d_start(4242));
    static int lo[MAZE3D_MAX * MAZE3D_MAX], hi[MAZE3D_MAX * MAZE3D_MAX];
    const int nc = maze3d_cells(), lamps = nc * nc;
    bool levels_ok = true;
    for (int i = 0; i < lamps; i++) {
        lo[i] = 256;
        hi[i] = 0;
    }
    for (int k = 0; k < 400; k++) {
        for (int i = 0; i < lamps; i++) {
            const int l = maze3d_lamp(2 * (i % nc) + 1, 2 * (i / nc) + 1);
            levels_ok &= l == 0 || l == 70 || l == 256;
            lo[i] = l < lo[i] ? l : lo[i];
            hi[i] = l > hi[i] ? l : hi[i];
        }
        maze3d_step(100);
    }
    int steady = 0, dead = 0, faulty = 0;
    for (int i = 0; i < lamps; i++) {
        steady += lo[i] == 256;
        dead += hi[i] == 0;
        faulty += lo[i] < 256 && hi[i] == 256;
    }
    CHECKF(maze3d_done() == 0 && levels_ok && steady + dead + faulty == lamps && dead > lamps / 100 &&
           dead < lamps / 12 && faulty > lamps / 20 && faulty < lamps / 5,
           "maze lamps: %d steady, %d dead, %d faulty of %d", steady, dead, faulty, lamps);
    maze3d_free();                                  /* (the tables freed: none to read, then made again) */
    CHECK(maze3d_block(1, 1) == MAZE3D_WALL && maze3d_trail(1, 1) == 0);
    CHECK(maze3d_start(99));
    bool same = true;
    for (int i = 0; i < MAZE3D_MAP_MAX * MAZE3D_MAP_MAX; i++) {
        same = same && a[i] == maze3d_block(i % MAZE3D_MAP_MAX, i / MAZE3D_MAP_MAX);
    }
    CHECK(same && maze3d_texel(0, 0) == MAZE3D_SEAM);
    /* the minimap: the start seen at once; more seen as it walks (and only drawn once seen: each wall seen a
     * square, but where the walker's dot covers it); the walker on it */
    int sx, sy, ex, ey;
    maze3d_ends(&sx, &sy, &ex, &ey);
    const int mm = MAZE3D_MAP(maze3d_cells());
    CHECK(is_maze3d_seen(2 * sx + 1, 2 * sy + 1) && !is_maze3d_seen(-1, 0) && !is_maze3d_seen(mm, 0));
    c.mini_wall = 0x1111;
    c.mini_floor = 0x2222;
    c.mini_trail = 0x3333;
    c.mini_exit = 0x4444;
    c.mini_me = 0xFFFF;
    int seen0 = 0, seen1 = 0;
    for (int i = 0; i < mm * mm; i++) {
        seen0 += is_maze3d_seen(i % mm, i / mm);
    }
    for (int t = 0; t < 120; t++) {                     /* two minutes' walk, drawn each half second */
        maze3d_step(500);
        maze3d_draw(px, 720, 720, 720, &c);
    }
    int walls_seen = 0, wx, wy;
    for (int i = 0; i < mm * mm; i++) {
        seen1 += is_maze3d_seen(i % mm, i / mm);
        walls_seen += is_maze3d_seen(i % mm, i / mm) && maze3d_block(i % mm, i / mm) == MAZE3D_WALL;
    }
    maze3d_walker(&wx, &wy);
    CHECKF(seen1 > seen0 + 50 && seen1 < mm * mm && is_maze3d_seen(2 * wx + 1, 2 * wy + 1),
           "maze3d seen: %d at the start, %d after, of %d", seen0, seen1, mm * mm);
    for (int i = 0; i < 720 * 720; i++) {
        px[i] = 0x0841;
    }
    maze3d_minimap(px, 720, 500, 30, 168, &c);
    const int k = 168 / mm < 2 ? 2 : 168 / mm;
    int wall_px = 0, me_px = 0, outside = 0;
    for (int y = 0; y < 720; y++) {
        for (int x = 0; x < 720; x++) {
            const uint16_t v = px[y * 720 + x];
            wall_px += v == 0x1111;
            me_px += v == 0xFFFF;
            outside += v != 0x0841 && (x < 500 - k - 4 || y < 30 - k - 4 || x >= 500 + k * mm + k + 4 ||
                                       y >= 30 + k * mm + k + 4);
        }
    }
    CHECKF(wall_px <= walls_seen * k * k && wall_px >= walls_seen * k * k - me_px && me_px > 20 && outside == 0, "maze3d minimap: %d wall px (%d walls seen, "
           "%d px a block), %d walker px, %d outside", wall_px, walls_seen, k, me_px, outside);
    maze3d_free();
}

int main(int argc, char **argv)
{
    static const test_t TESTS[] = {
        {"bit tables", test_bits},           {"canonical hash", test_canon},       {"search", test_search},           {"gameplays search", test_plays_search},      {"avatar search", test_avatar_search},      {"avatar tones", test_avatar_tones},           {"geometry", test_geometry},         {"built-in puzzles", test_builtin},
        {"generator", test_generate},        {"determinism (golden)", test_determinism},
        {"layout texts and .sdx", test_texts_and_sdx}, {".sdx edge cases", test_sdx_edges},
        {"hints", test_hints},               {"learn", test_learn},
        {"rules check", test_conflicts},     {"Flatmates and Mathrax", test_flatmates_mathrax},
        {"Point Symmetry and Before Nine", test_psym_b9}, {"Quadro and Anti-Queen 9s", test_quadro_aq9},
        {"Next to Nine and Clone Sudoku", test_n9_clone},
        {"Search Nine", test_s9},       {"Battlefield", test_bf},
        {"Sequence Lines", test_seq}, {"Same Difference and Product Dots", test_samediff_pdot},
        {"Anti-XV, Jigsaw X and Ratio Dots", test_antixv_jigx_ratio},  {"Battenburg", test_batten},
        {"Percent Sudoku and Clockface", test_percent_clock},
        {"Doublers", test_doublers},
        {"Jigsaw 6x6, 7x7, 8x8", test_jig7}, {"Calcudoku Killer", test_calc},     {"hint words", test_hint_words},
        {"share", test_share},               {"daily puzzle", test_daily},
        {"undo history", test_history},      {"import parsing", test_import_parse},
        {"rain (screen saver)", test_rain},
        {"attractor (screen saver)", test_attractor}, {"boids (screen saver)", test_boids},
        {"lissajous (screen saver)", test_lissajous}, {"pendulum (screen saver)", test_pendulum},
        {"automata (screen saver)", test_automata}, {"3D automata (screen saver)", test_automata3d},
        {"stars (screen saver)", test_stars},
        {"Mandelbrot (screen saver)", test_mandel},
        {"liquid mixing (screen saver)", test_fluid},
        {"water ripples (screen saver)", test_ripple},
        {"galaxy collision (screen saver)", test_galaxy},
        {"Ising magnet (screen saver)", test_ising},
        {"Cloth (screen saver)", test_cloth},
        {"3D maze (screen saver)", test_maze3d},
        {"snake (screen saver)", test_snake},
        {"hourglass (screen saver)", test_hourglass},
        {"Galton board (screen saver)", test_galton},
        {"music visualizer (screen saver)", test_viz},
        {"four in a row", test_four},
        {"reversi", test_reversi},
        {"mines", test_mines},
        {"pairs", test_pairs},
        {"nonogram", test_nono},
        {"dots and boxes", test_dots},
        {"sliding tiles", test_slide},
        {"lights out", test_lights},
        {"five in a row", test_five},
        {"mancala", test_mancala},
        {"checkers", test_checkers},
        {"sea battle", test_sea},
        {"morris", test_morris},
        {"peg solitaire", test_peg},
        {"spectrum analyzer", test_spectrum},
        {"note spectrum", test_notes},
    };
    sudoku_geom_init();
    int failed_tests = 0;
    for (size_t i = 0; i < sizeof(TESTS) / sizeof(TESTS[0]); i++) {
        if (argc > 1 && !strstr(TESTS[i].name, argv[1])) {
            continue;
        }
        int before = s_failed;
        clock_t t0 = clock();
        TESTS[i].fn();
        double ms = (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC;
        bool ok = s_failed == before;
        failed_tests += !ok;
        printf("%s  %-24s %7.0f ms\n", ok ? "ok  " : "FAIL", TESTS[i].name, ms);
    }
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed ? 1 : 0;
}
