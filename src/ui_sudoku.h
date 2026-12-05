/**
 * @file ui_sudoku.h
 * @ingroup ui_sudoku
 * @brief The UI's public functions: start-up, notices, and what serial control asks of it.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup ui_sudoku UI
 * @brief The touch UI (LVGL 9): start-up, notices, the screen saver, and the functions serial
 *        control (devctl) uses; each screen is a file of its own (ui_*.c, sharing ui_internal.h).
 *
 * | File          | What's in it |
 * |---------------|--------------|
 * | ui_sudoku.c   | start-up: the card and sudoku.db read, the settings applied, the screens built, the timers |
 * | ui_splash.c   | the start-up screen: a loading bar and what start-up is doing |
 * | ui_notice.c   | notices: a banner for a while, or one that stays while something runs |
 * | ui_saver.c    | the screen saver: the dim clock, then dark, power saving; the waking tap |
 * | ui_lock.c     | the lock screen and Settings' PIN setup (@ref topic_lock) |
 * | ui_remote.c   | for devctl: digits into the game, the game as text, the screen's name, what uses the card, the Benchmarking panel |
 * @{
 */

/**
 * @brief Builds the screens and shows Home: the card and sudoku.db read first (the settings and
 *        the game in progress live there), Wi-Fi started, the settings applied, the timers started.
 *        Call after bsp_lvgl_start() and store_init().
 * @return ESP_OK, or ESP_ERR_NO_MEM
 */
esp_err_t sudoku_ui_start(void);

/**
 * @brief Shows a message banner at the bottom of the screen for a while.
 * @param[in] text  the message
 * @param[in] ms    how long, ms
 */
void sudoku_ui_notice(const char *text, uint32_t ms);
/**
 * @brief A banner that stays while something runs (drawn at once, so it shows even while the
 *        caller holds the UI); called again, its text changes.
 * @param[in] text  the message
 */
void sudoku_ui_progress(const char *text);
/**
 * @brief Gives the banner of sudoku_ui_progress() its last text and removes it after a while (with
 *        no progress banner up: a plain notice).
 * @param[in] text  the message
 * @param[in] ms    how long, ms
 */
void sudoku_ui_progress_done(const char *text, uint32_t ms);

/** @name Writing the flash
 *  Writing the flash makes the panel flicker cyan (the display can't reach its frame buffer
 *  meanwhile), so the screen is dark during it. Call from the LVGL task.
 *  @{ */
/**
 * @brief Covers the screen with a card that takes every tap, before the flash is written.
 * @param[in] title  the card's title
 * @param[in] text   what is happening (and that the screen goes dark)
 */
void sudoku_ui_flash_busy(const char *title, const char *text);
/** @brief Turns the screen off (and keeps the screen timeout from firing) while the flash is written. */
void sudoku_ui_flash_dark(void);
/** @brief The screen back on, and the card removed. */
void sudoku_ui_flash_done(void);
/** @} */

/** @brief Turns the screen off now, as its timeout does (with the lock screen under it, if that's on); the next tap wakes it. For serial control. */
void sudoku_ui_screen_off(void);
/** @brief Where a screen saver's time went during a measurement (sudoku_ui_perf()). */
typedef struct {
    uint32_t frames;                      /**< the saver's frame ticks */
    uint64_t tick_us;                     /**< their time, us: calc + draw + flush */
    uint64_t calc_us;                     /**< working out (before saver_perf_mark()), us */
    uint64_t draw_us;                     /**< painting the picture, us */
    uint64_t flush_us;                    /**< flushing it from the cache and marking it for redraw, us */
    uint32_t tick_max_us;                 /**< the longest tick, us */
    uint32_t refreshes;                   /**< LVGL's screen refreshes */
    uint64_t refresh_us;                  /**< their time, us (rendering the changed areas onto the panel) */
    uint32_t refresh_max_us;              /**< the longest, us */
    uint32_t painted;                     /**< pictures the painter swapped in (saver_painter_start(); 0: none) */
    uint64_t paint_us;                    /**< their painting's time, us (in the painter's task) */
    uint32_t ms;                          /**< how long it measured, ms */
    int saver;                            /**< the screen saver showing (store_saver_t), or -1: none or dark */
} sudoku_ui_perf_t;
/**
 * @brief Runs the UI for a while, as loop() does, timing the screen saver showing: its frame ticks split
 *        into working out, painting and flushing, and LVGL's screen refreshes (any screen's). For
 *        serial control (devctl's perf); only run it from the LVGL task.
 * @param[in] ms  how long, ms
 * @param[out] out  gets the sums
 */
void sudoku_ui_perf(uint32_t ms, sudoku_ui_perf_t *out);
/**
 * @brief Shows a screen saver now, whatever Settings chose (and without changing that), as the screen
 *        timeout would: on the black cover, with the lock screen under it if that's on; one already
 *        showing (or the dark screen) is swapped for it. The next tap wakes the screen. For serial
 *        control (devctl's saver).
 * @param[in] mode  store_saver_t (Dark: the screen dark at once)
 * @return false if there's no such saver
 */
bool sudoku_ui_screen_saver(int mode);
/**
 * @brief The next 3D maze screen saver shown walks its first maze straight to the exit, the shortest way (a quick
 *        look at the ending: the doors, space). For serial control (devctl's "saver 30 exit"); taken once.
 * @param[in] on  do (false: walk it as usual)
 */
void saver_maze3d_shortcut(bool on);
/**
 * @brief The next snake screen saver shown starts its first snake 4 cells short of filling the
 *        grid (a quick look at the ending: the full snake, its dead face). For serial control (devctl's "saver 31
 *        exit"); taken once.
 * @param[in] on  do (false: start as usual)
 */
void saver_snake_shortcut(bool on);

/**
 * @brief Enters digits in the game on screen, as if typed on the pad (moves, undo, the replay,
 *        sounds, mistakes, and the solve if it's finished). For serial control (devctl "fill").
 *
 * Checked first: nothing is entered if any pair can't be (no game shown, solved or paused, a cell
 * not on the board or a given, a digit out of range). A cell that already holds its digit is left
 * as it is.
 * @param[in] cells   the cells, 0..80 row by row
 * @param[in] digits  each one's digit
 * @param[in] n       how many
 * @param[out] why     gets why not, on -1
 * @param[in] why_n   its size
 * @return how many were entered, or -1
 */
int sudoku_ui_fill(const uint8_t *cells, const uint8_t *digits, int n, char *why, size_t why_n);
/**
 * @brief Text into the box of the on-screen keyboard showing (the name and search dialog, Wi-Fi's password, a file's
 *        name), as if typed: added at the cursor, within the box's length limit. For serial control (devctl "type").
 * @param[in] text   what to type
 * @param[out] out    gets the box's text after it, or why not (on -1)
 * @param[in] out_n  its size
 * @return how many characters went in, or -1: no keyboard showing
 */
int sudoku_ui_type(const char *text, char *out, size_t out_n);
/**
 * @brief A key of the on-screen keyboard showing: "enter" (or "ok", as its OK key: the dialog's OK, Search, Save ...),
 *        "backspace", "clear" (the whole box) or "cancel". For serial control (devctl "key").
 * @param[in] name  the key
 * @param[out] why   gets why not, on false
 * @param[in] why_n  its size
 * @return false: no keyboard showing, or no such key
 */
bool sudoku_ui_key(const char *name, char *why, size_t why_n);

/** @brief The game on screen, for serial control (devctl "state"). */
typedef struct {
    char name[48];               /**< "Easy #15", "Daily Hyper Hard, 19 Nov", ... */
    const char *variant;         /**< "Classic", "X-Sudoku", ... */
    int size;                    /**< 9, or 6 (Mini), or 4 (Kids) */
    int filled;                  /**< digits on the board */
    int cells;                   /**< cells on it */
    bool solved;                 /**< solved */
    bool paused;                 /**< paused */
    bool practice;               /**< a Learn practice */
    bool attack;                 /**< a time attack */
    uint32_t seconds;            /**< the game's clock */
    unsigned mistakes;           /**< mistakes made */
    unsigned hints;              /**< hints used */
} sudoku_ui_state_t;
/**
 * @brief The game on screen.
 * @param[out] st     gets its state
 * @param[out] board  gets 81 characters and a terminator, row by row (cell 0 top left): '1'-'9' a given,
 *               'a'-'i' a digit entered (a = 1), '.' empty, '#' not on the board (Mini)
 * @return false: no game on screen
 */
bool sudoku_ui_state(sudoku_ui_state_t *st, char board[82]);
/**
 * @brief The mini game on screen as text (its MINI, ROW, CLUE and TAP lines: docs/devctl-protocol.md).
 * @param[in] out  where the lines go (printf-like)
 * @return false: no mini game on screen (nothing written)
 */
bool sudoku_ui_mini(void (*out)(const char *fmt, ...));

/**
 * @brief Where the board is, for scripts (devctl "screen").
 * @param[out] buf  gets "home1" / "home2" (the menu's page), "list", "game", "stats", "settings",
 *             "sysmon", "players", "trophies", ... ("other" for the rest), with "+dialog" when a
 *             dialog or overlay covers it
 * @param[in] n    its size
 */
void sudoku_ui_screen_name(char *buf, size_t n);

/** @brief Where sudoku_ui_inspect() writes its lines (one at a time, no new line at the end). */
typedef void (*sudoku_ui_line_fn)(const char *line);

/**
 * @brief What a finger can tap now (devctl "ui"; ui_inspect.c): first "UI screen NAME WHERE" (WHERE: screen,
 *        dialog, lock, dark), then one line a target, "UI PATH ID X1 Y1 X2 Y2 KIND STATE "TEXT"":
 *        its path ("s.3.0.2"; a matrix key "...#7"), LVGL's widget id ("button12", "-" without LV_USE_OBJ_ID), the
 *        rectangle shown on the screen (inclusive), its kind (button, key, kbkey, switch, checkbox, slider,
 *        dropdown, roller, textbox, arc, tappable, backdrop), its state (disabled, checked, focused, partial; "-"
 *        for none) and its text (symbols as "[close]"). Call from the LVGL task.
 * @param[in] out  where the lines go
 * @return the targets listed
 */
int sudoku_ui_inspect(sudoku_ui_line_fn out);

/**
 * @brief Finds one target of sudoku_ui_inspect()'s to tap (devctl "tap TEXT"): by its path ("s.5.2.0.1",
 *        "t.2.0.1.2.0#3"), its LVGL id ("lv_button52"), or its text, case ignored: best the whole text or one of
 *        its " | " parts, symbols left out ("Puzzles", "List", "Continue"), then a symbol's name ("close",
 *        "[search]"), then a piece of the text. Only one target may match best, and not a disabled one.
 * @param[in]  sel   what to look for
 * @param[out] x     the target's centre, from the left (when found)
 * @param[out] y     and from the top
 * @param[out] what  found: "PATH X Y "TEXT""; else why not (nothing matches; several do, the first few named;
 *                   it's disabled)
 * @param[in]  n     its size
 * @return true if found
 */
bool sudoku_ui_find(const char *sel, int *x, int *y, char *what, size_t n);

/**
 * @brief Deletes a saved or imported collection, as the Puzzles screen's Delete collection does (devctl
 *        "colldel"): its puzzles stay on the board, with their solves, History and Gameplays; an
 *        imported one's file can be imported again. The screens are brought up to date; the Puzzles
 *        screen keeps the collection it showed (by name), or its tab's first if that one went.
 * @param[in] tab    its tab: 1 saved (made on the board), 2 imported (COLL_TAB_*, collections.h)
 * @param[in] id     its id (coll_id(): its row in sudoku.db)
 * @param[out] msg    gets what happened ("variant-examples deleted", or why not)
 * @param[in] n      its size
 * @return true if it was deleted
 */
bool sudoku_ui_coll_delete(int tab, int id, char *msg, size_t n);

/**
 * @brief Opens a puzzle of a collection on the game screen, as tapping it on the Puzzles screen does (devctl
 *        "open"): the game in progress, an unfinished one resumed, or a new start; the game's List goes back to
 *        that collection. Refused while a dialog or overlay is open (the lock screen among them) or a time attack
 *        runs. Without a card, a game in progress makes a dialog ask first, as on the screen.
 * @param[in] tab     the collection's tab: 0 built-in, 1 saved, 2 imported (COLL_TAB_*, collections.h)
 * @param[in] id      its id (coll_id(): built-in 1-16, else its row in sudoku.db; devctl "colls" lists them)
 * @param[in] number  the puzzle's number in it, from 1
 * @param[out] msg    gets the puzzle's name ("Easy #5", with " (asking first)" when a dialog asks), or why not
 * @param[in] n       its size
 * @return true if it was opened (or a dialog asks first)
 */
bool sudoku_ui_open_puzzle(int tab, int id, int number, char *msg, size_t n);

/**
 * @brief A part of a puzzle sent by sound (devctl / Gibberlink "pz \<id\> \<i\>/\<n\> \<part\>",
 *        another board's Share > Send by sound). When the last part is in, the puzzle is checked
 *        (one solution), kept in Puzzles > Saved > "Received" and offered to play.
 * @param[in] args  what follows "pz"
 * @param[out] out   gets "OK pz 1/3", "OK pz done" or "ERR pz: ..."
 * @param[in] n     its size
 * @return true if it went in
 */
bool sudoku_ui_puzzle_part(const char *args, char *out, size_t n);

/**
 * @brief What's using the microSD card right now (an MP4 export, a screenshot, Files, a firmware
 *        update, formatting, the USB drive, sudoku.db's worker). devctl genbench waits for none.
 * @return a few words, or NULL when nothing is
 */
const char *sudoku_ui_io_busy(void);

/**
 * @brief One step back towards Home, for devctl home: what the BOOT button's Back would press (the dialog on
 *        top's way out, else the screen's "‹ Back" button), but without waking a dark screen (the steps go on under
 *        the screen saver, or under the lock screen, which stays) or starting the saver on Home. It never
 *        interrupts what can't be (sudoku_ui_io_busy(): a firmware update, an MP4 export, ...; the flash being
 *        written: avatars or Sounds installed) or drops work that leaving loses: a time attack, a Learn practice
 *        with entries, the digits typed into Enter puzzle (an empty one is closed). A puzzle being made, or Enter
 *        puzzle's check, is waited for. Call from the LVGL task, and let LVGL run between steps (dialogs close async).
 * @param[out] why  what it did, or why it can't go on
 * @param[in]  n    its size
 * @return 1: a step taken, or waiting (call again); 0: on Home (its first page), no dialog open; -1: it can't (why)
 */
int sudoku_ui_home_step(char *why, size_t n);

/**
 * @brief A full-screen panel that blocks the screen (title "Benchmarking", the text under it), or
 *        updates its text (devctl genbench).
 * @param[in] text  the text; NULL takes the panel away
 */
void sudoku_ui_busy(const char *text);

/**
 * @brief devctl genbench: the puzzle generator to itself while it runs.
 * @return false: New puzzle or Learn is using it (then nothing to end)
 */
bool gen_bench_begin(void);
/** @brief devctl genbench is done with the generator. */
void gen_bench_end(void);

/** @} */

#ifdef __cplusplus
}
#endif
