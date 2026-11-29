/**
 * @file devctl.h
 * @ingroup devctl
 * @brief Serial control: commands on the USB-UART port, for documentation and testing.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup devctl Serial control (devctl)
 * @brief Commands on the USB-UART port that take screenshots, play touches, move files and run SQL,
 *        so screens can be captured and tested by a script (tools/devctl.py).
 *
 * @verbatim
 * Serial control for documentation and testing: commands on the USB-UART
 * port (Serial, a line each) take screenshots and play touches, so screens
 * can be captured by a script (tools/devctl.py). Runs in the LVGL task.
 * The full protocol: docs/devctl-protocol.md (keep the two in step).
 *
 *   ping                      -> "OK pong"
 *   baud <n>                  -> "OK baud <n>", then the port runs at n baud
 *   tap <x> <y>               a short tap (pressed 120 ms)
 *   long <x> <y> [ms]         a long press (default 1000 ms)
 *   swipe <x1> <y1> <x2> <y2> [ms]   a drag (default 300 ms)
 *   press <x> <y> / move <x> <y> / release    by hand
 *   wait <ms>                 let the UI run (animations, the database)
 *   screenoff                 turn the screen off as its timeout does (the next tap wakes it)
 *   perf [ms]                 run the UI for ms (default 5000, at most 60000) as usual, timing the
 *                             screen saver showing -> "PERF saver=<n|none> <ms> ms: <frames> frames,
 *                             <fps> fps; tick avg <us> us (calc <us>, draw <us>, flush <us>), max <us>
 *                             us; refresh <k> x, avg <us> us, max <us> us; busy <pct>%" (calc: working
 *                             out; draw: painting the picture; flush: cache flush and marking for
 *                             redraw; refresh: LVGL putting it on the panel; busy: ticks and refreshes
 *                             as a share of the time). Serial only
 *   saver <n>                 show screen saver n now (store_saver_t: the numbers of sudoku.db's
 *                             saver_clock, 0 Dark ...) without changing the one Settings chose; one
 *                             showing is swapped for it (the next tap wakes the screen);
 *                             "ERR saver: ..." for no such saver
 *   clock                     -> "OK clock wifi=<state> time=set YYYY-MM-DD HH:MM:SS" (local) or
 *                             "OK clock wifi=<state> time=unset"; state: off, starting, idle,
 *                             connecting, connected, failed, no-radio
 *   settime <Unix ms> [<IANA zone>]   set the clock (and the time zone, as Settings > Network does; one
 *                             it offers, or nothing changes) -> "OK settime YYYY-MM-DD HH:MM:SS"
 *                             (local); serial only (devctl.py synctime sends the computer's)
 *   state                     the game on screen: "STATE name=\"...\" variant=... size=9 solved=0
 *                             paused=0 filled=36/81 time=12 mistakes=0 hints=0", "BOARD <81 chars>"
 *                             (row by row: 1-9 given, a-i entered, . empty, # off the board);
 *                             "ERR state: no game on screen"
 *   fill <cell> <digit> ...   digits into the game on screen, as if typed (cells 0..80 row by
 *                             row; the numbers after "fill" in pairs, any separators:
 *                             "fill 12:5 13:7", "fill (12,5),(13,7)"); all or nothing
 *                             -> "OK fill <entered>" or "ERR fill: <why>"
 *   type <text>               text (spaces too) into the box of the on-screen keyboard showing,
 *                             as if typed -> "OK type <added> \"<the box now>\"" or "ERR type: ..."
 *   key <enter|ok|backspace|clear|cancel>   a key of that keyboard (enter: its OK key, the
 *                             dialog's OK) -> "OK key <name>" or "ERR key: ..."
 *   heap [1]                  -> "HEAP internal <free>, largest <n>, ...; dma ...; psram ..." (1: per region too)
 *   genbench <variant|all> [level|all] [n]   the puzzle generator's time: n puzzles (default 5,
 *                             at most 200) of each, fixed seeds, on the worker core, the CPU at
 *                             full speed even while the screen is dark (power save) -> "GENBENCH CPU
 *                             <MHz> MHz, ...", then a line each: "GENBENCH <variant> <level>: avg <ms>
 *                             ms, min <ms>, max <ms>; on level <k>/<n>; <clues> clues"; "ERR genbench:
 *                             ..." when the generator is busy (New puzzle, Learn), a puzzle is being
 *                             solved (the game screen open, not solved), the microSD card is in use
 *                             (an MP4 export, a screenshot, Files, a firmware update, formatting,
 *                             the USB drive, sudoku.db's worker) or a name doesn't match.
 *                             A full-screen "Benchmarking" panel blocks the screen while it runs
 *   bench [n]                 n full-screen redraws of the screen shown (default 30) -> "BENCH <n> frames:
 *                             avg <us> us, min <us> us, max <us> us (<fps> fps)"
 *   shot                      the screen, as lines (below)
 *
 * Files on the microSD card (paths from its root, %XX for spaces):
 *   ls [dir]                  -> "L d 0 <name>" / "L f <size> <name>" lines
 *   get <path>                -> "FILE BEGIN <size>", "F <n> <base64>" lines, "FILE END <bytes> <crc32>"
 *   put <path> <size> <crc32> -> "READY"; then "D <base64 of up to 96 bytes>" lines, with
 *                                "ACK <bytes>" after every 12 (send the next 12 then); written
 *                                to <path>.part, renamed to <path> once the CRC matches
 *   mv <from> <to>, rm <path> (a file or an empty folder), mkdir <path>
 *   import <path>             imports a puzzle file on the card (.sdm, .sdx, .txt, .opensudoku) as
 *                             Settings > Data > Import does, and waits (up to 5 min) -> "IMPORT
 *                             <what happened>", "OK import <imported> <left out>"; or "ERR import: ..."
 *                             (imported already, no puzzle with one solution, no sudoku.db)
 * sudoku.db is open: it can be read, not replaced, renamed or deleted.
 *
 * Collections on the Puzzles screen's Saved and Imported tabs (names with %XX for a space, as paths):
 *   colls                     -> "COLL <builtin|saved|imported> <id> <puzzles> <name>" lines (the
 *                                tabs' order), then "OK colls <n>"
 *   open builtin|saved|imported <id> <number>   opens that puzzle on the game screen, as a tap on
 *                                the Puzzles screen does -> "OK open Easy #5" or "ERR open: <why>"
 *   colldel saved|imported <id>   deletes it as the Puzzles screen's Delete collection does: its
 *                                puzzles stay on the board (solves, History, Gameplays); an imported
 *                                file can be imported again -> "OK colldel <name> deleted" or
 *                                "ERR colldel: <why>"
 *
 * Every command answers "OK <command>" (or "ERR <why>") once done.
 *
 * A screenshot is the panel's frame buffer (what the screen shows),
 * 720 x 720 RGB565 (little-endian), run-length coded: runs of 1..256 equal
 * pixels as [count - 1][pixel low][pixel high]. It comes as text lines, so
 * log lines from other tasks can be told apart:
 *   SHOT BEGIN <width> <height>
 *   S <n> <base64 of up to 96 bytes>      n = 0, 1, 2, ...
 *   SHOT END <bytes> <crc32 of all bytes, hex>
 * @endverbatim
 * @{
 */

/** @brief Reads and runs any commands waiting on the port. Call from loop() (the LVGL task). */
void devctl_poll(void);

/**
 * @brief Runs one command line from elsewhere (gibberlink.h: commands as sound), in the LVGL task.
 *
 * Only touches, wait (at most 10 s), fill, state (one line: "OK state s<0|1> <board>"), ping, heap
 * (short), screenoff, saver and pz; not shot, files, sql, baud or bench.
 * @param[in] line      the command
 * @param[out] out  the answer ("OK ..." / "ERR ...", one line), not sent to the port
 * @param[in] n         out's size
 * @return true if the answer is OK
 */
bool devctl_run_line(const char *line, char *out, size_t n);

/** @} */

#ifdef __cplusplus
}
#endif
