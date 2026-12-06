# Development

[← README](../README.md) · [Features](features.md) · [How to play](how-to-play.md) · [Data & storage](data.md) · [Building](building.md) · [Development](development.md) · [Remote control](devctl.md)

Regenerating the embedded data, changing colours and sounds, and the source layout. How the parts work inside (starting with the [database design](internals/database.md)) is under [Internals](internals/README.md).

## Regenerating data

**Puzzles**: the `.opensudoku` files are in `tools/opensudoku/`. To change the embedded set, edit `COLLECTIONS` in `tools/gen_puzzles.py` and run:
```
python3 tools/gen_puzzles.py
```
This rewrites `src/puzzles_data.c` and `src/puzzles_count.h`. It stops with an error if a puzzle is malformed or doesn't have exactly one solution. The download command for the source files is in the script's header. The list screen shows at most 100 puzzles per collection.

**Fonts**: the grid digits (44 px, and 52 px for Digit size: Large), the timer and Mathrax's circle clues (12 px: the digits, E, O and + − × ÷, which LVGL's own Montserrat 12 lacks) use Montserrat Medium, converted with lv_font_conv 1.5.2:
```
FONT=~/Arduino/libraries/lvgl/scripts/generators/built_in_font/Montserrat-Medium.ttf
npx lv_font_conv --no-compress --no-prefilter --bpp 4 --size 44 --font $FONT \
    -r 0x20,0x30-0x39 --format lvgl --lv-include lvgl.h -o src/fonts/font_digits_44.c
npx lv_font_conv --no-compress --no-prefilter --bpp 4 --size 36 --font $FONT \
    -r 0x20,0x30-0x3A --format lvgl --lv-include lvgl.h -o src/fonts/font_timer_36.c
npx lv_font_conv --no-compress --no-prefilter --bpp 4 --size 52 --font $FONT \
    -r 0x20,0x30-0x39 --format lvgl --lv-include lvgl.h -o src/fonts/font_digits_52.c
npx lv_font_conv --no-compress --no-prefilter --bpp 4 --size 12 --font $FONT \
    -r 0x20,0x2B,0x30-0x39,0x45,0x4F,0xD7,0xF7,0x2212 --format lvgl --lv-include lvgl.h -o src/fonts/font_clue_12.c
```

## Changing the colours

Both colour schemes are tables at the top of `src/ui_common.c`: `PAL_DARK` and `PAL_LIGHT`. They set the background, text, grid lines and each cell highlight state.

## Tuning the sounds

The effects are note tables at the top of `src/sfx.c`. Each note has a frequency, a length in ms, a waveform (sine, triangle or square) and a level. `SFX_VOLUME` sets the codec volume, 70 % by default.

## Code style

`make format` formats the project's own C and C++ sources, headers and the sketch (`esp32p4_sudoku.ino`) with astyle (`.astylerc`: K&R braces, 4-space indents, every `if` / `for` / `while` / `else` body in braces on its own lines; blocks already on one line, like one-line accessors, stay). `make format-check` lists the files that need it and fails if any do, changing nothing. Vendored code (SQLite, the QR Code generator, ggwave in `src/ggwave/`, `extras/lv_conf.h`) and generated files (puzzles, avatars, fonts) are left out. astyle 3.1 doesn't brace a loop whose body is itself an `if` / `for`; `tools/brace_nested.py` does, between two astyle passes. It also has a bug: a `<<` inside a designated initializer (`.pin_bit_mask = 1ULL << gpio,`) misaligns the following lines, so keep such shifts in parentheses.

## Code documentation

`make doxygen` builds HTML documentation of the firmware's code into `build/doxygen/html/index.html` (each release also puts it online, at https://edipermadi.github.io/esp32p4_sudoku/code/) (Doxygen with Graphviz: `apt install doxygen graphviz`; settings in `Doxyfile`). Every source file, function and structure is there with its code, documented or not. The main page (`src/mainpage.dox`) says what the firmware does, where to start, how it runs, the conventions and the build commands. The **Screens** page (`src/screens.dox`) is a state diagram of every screen and how a tap leads from one to another, drawn by Graphviz from the `@dot` block there: a new screen, or a new way between two, needs a line in it. Under **Topics** (`src/topics.dox`) each screen's UI and core files are bundled: Game, Puzzles, Statistics, History, Gameplays and Replay, Trophies, Players, Files, Settings, System monitor, Lock screen; next to them the UI's start-up, Media and Board support. All of the firmware's own code is documented in Doxygen's `/** ... */` style: every file, function (`@brief`, `@param`, `@return`), structure, member, variable and macro. A new screen's UI and core go under a topic of their own: a `@defgroup` in `topics.dox` and an `@ingroup` line in each. Vendored and generated code is left out, as in `make format`. Warnings (a documented function missing a parameter, a malformed tag) go to `build/doxygen/warnings.log`, and `make doxygen` prints how many.

## Diagrams

The flowcharts in the docs (start-up, opening `sudoku.db`, the screen saver and lock screen, a move, saving, solving, hints, generating, importing, USB lending, Gibberlink, Send by sound, video playback, achievements, the 3D maze walker, the snake screen saver ...) are Graphviz files in `docs/diagrams/*.dot`, with their rendered `.svg` next to them, committed so GitHub and the docs site show them without Graphviz. After changing a `.dot` file, run `make diagrams` (needs `dot`: `apt install graphviz`) and commit both. A flowchart describes the code: when the flow it shows changes, change it too. The shared look is at the top of each file ([docs/diagrams/README.md](diagrams/README.md)).

## Tests

The parts of the firmware that are plain C run on a PC too: `make -C tests` builds them with the host's compiler (AddressSanitizer and UBSan on) and runs `tests/test_main.c` in a few seconds, no board needed:

| Test | What it checks |
|---|---|
| geometry | each fixed variant's board: cells, units, peers, boxes of n cells (Classic, X-Sudoku, Hyper, Mini 6x6, Kids 4x4) |
| built-in puzzles | all 1600 have exactly one solution, and the solver's is a valid grid |
| generator | every variant at Easy and Medium (Hard for some): one solution, givens on the board, the grader agrees with the level, Kids 4x4 never above Medium |
| determinism (golden) | the same seed makes the same puzzle, and five pinned hashes: daily puzzles are made from the date, so a generator change that alters them fails here |
| layout texts and .sdx | each variant's layout to text and back, and whole puzzles through an `.sdx` line both ways (plain and packed givens) |
| .sdx edge cases | `.sdm` lines, names and numbers, bad lines rejected, packed runs of empty cells, a Classic puzzle in one Send-by-sound part |
| hints | the hint engine walks puzzles of several variants to their solution, a right digit at every step |
| pairs | Games → Pairs: every size deals each face on exactly two cards, a perfect memory clears it in one move a pair, two players' turns (a miss passes, a match plays again), scores and the winner |
| nonogram | Games → Nonogram: each size's pictures are filled in by the line solver alone, the clues match the picture, a 5 x 5 one has exactly one answer (every way of filling it tried), the solver never settles a cell wrongly on any picture, and finds two answers and clues that can't fit; marking, the lines' and the whole's solved check |
| dots and boxes | Games → Dots and Boxes: a box won by its fourth side plays again, Undo puts back everything, random games add up to every box; the search against trying every line (endgames of 4 to 8 lines), Hard's line keeps the best result there is, and each level beats the one below |
| sliding tiles | Games → Sliding tiles: every 3 x 3 order reachable from the solved one found by search (half of all orders), the solvable test agrees with it, shuffles are solvable and not solved, a tap slides a whole row or column part |
| lights out | Games → Lights Out: on 3 x 3 and 4 x 4 every set of presses tried, the solver finds the fewest presses for every pattern that can be cleared (all 512 on 3 x 3, 4096 of 65536 on 4 x 4) and refuses the rest; on 5 x 5 to 7 x 7 what it solves clears (5 x 5: about one pattern in four); deals clear, need at least the side's presses, and `best` is the fewest; pressing and restarting |
| five in a row | Games → Five in a row: a five across, down and both slants, and six; four at an edge isn't one (no wrap); Undo, the winning line, white first, a full board with no five a draw; the board's player takes a five and (above Easy) blocks a four and an open three; Hard finds a win by fours; Medium beats Easy and Hard beats Medium (both colours, 8 games each; prints the scores and the most positions a move took) |
| mancala | Games → Mancala: a sowing into the store plays again, a big pit goes round skipping the other store, a capture, the end's sweep, Undo, the seeds always adding up; Kalah 6's 72 seeds; the empty capture (and not without it); Oware: no store sown into, a capture chain of 2s and 3s, a grand slam taking nothing, 12 or more skipping their pit, having to feed an empty row (and the end when nothing can), more than 24 ending it; the board's player plays again and takes a capture; Medium beats Easy and Hard beats Medium in every rule (prints the scores and the most positions a move took) |
| checkers | Games → Checkers: the moves from the start counted to 6 deep (English draughts' known counts), a jump a must, a double jump, two ways on, a man crowned by a jump stopping, a king jumping back, the side with no move losing, a quiet draw, Undo, random games, and Medium beating Easy, Hard beating Medium |
| sea battle | Games → Sea battle: fleets the right ships never touching, a miss, a hit, a sink clearing the water round it, a cell not fired at twice, the end; each gunner sinks a whole fleet, never fires twice at a cell, never aims by a ship it hasn't found, and Hard needs fewer shots than Medium, Medium than Easy |
| morris | Games → Morris: the board's 24 points and 32 lines, the placing moves, a mill taking only a piece outside a mill (any when all are in one), moving along the lines, flying with three, losing with two or shut in, the quiet draw, Undo, random games keeping every piece counted, and Medium beating Easy, Hard beating Medium |
| spectrum analyzer | Tools → Spectrum analyzer: the FFT against a plain DFT, a full-scale sine reading 0 dB in its bin and the peak found within a few Hz between bins, silence at the floor, the log axis both ways, a column over a loud bin showing it, the planned columns reading the same as working them out each time, the levels and the colour map getting brighter all the way up |
| note spectrum | Tools → Note spectrum: note names (C4, C#4, C-1, G9) and frequencies, a sine at notes across A2 to C8 at 24 kHz (and at the bottom, middle and top of the whole MIDI range at 48 kHz) reading its level within 1 dB with each neighbouring semitone 25 dB or more under it and nothing else within 20 dB, notes outside the range reading nothing, a C major chord's three notes found as the notes sounding (the loudest two when there's room for two), noise's small bumps and silence finding none |
| peg solitaire | Games → Peg solitaire: the 33 holes, a jump and Undo, the ends, every pattern finished in the centre by following the hints jump by jump, and the solver (its symmetries and pagoda cuts) agreeing with a plain search on 400 small positions |
| mines | Games → Mines: each level's size and mines, the first opening safe and opening an area, every deal cleared by the hint alone (so by logic, never a mine), flags on and off, chording (and losing with a wrong flag), opening a mine |
| reversi | Games → Reversi's rules (the opening moves, flips several ways at once and none across an edge, passes, a wipe-out, the end, Undo back to the start) and the board's player: Hard's endgame moves keep the best margin there is (checked against every line of play), it keeps to its budget, and each level beats the one below |
| four in a row | Games → Four in a row's rules (wins across, up and both slants, no wrapping between columns, full columns, draws, Undo), and the board's player: it takes a win and blocks one, Hard keeps to its node budget, and each level beats the one below |

`make -C tests examples` remakes [`docs/variant-examples.sdx`](variant-examples.sdx), the example puzzles of the [variant pages](variants/README.md) (`tools/variant_examples.c`: one puzzle per variant whose first steps need its own rule, and those steps printed with their reasons; `tests/variant_examples - kropki` prints one variant). Each page's screenshot is that puzzle opened from Puzzles → Imported → variant-examples after importing the file: `python3 tools/variant_shots.py --port /dev/ttyACM1` takes all 20 (or `... kropki 18` some), closing a rules card if one pops up; Imported must open on that collection (the first one there, or the one shown last). `python3 tools/walkthrough.py --all` (or `... kropki`) solves each page's example to the end, one single at a time (`tests/variant_examples --json`: every ruled-out cell or digit with its reason, down to the variant's rule, from `sudoku_fits_why()`), draws a picture per step with PIL (no board needed; the board's layout as on the device: regions, tints, cages, marks, thermometers, circles, sums) into `docs/screenshots/variants/<page>-walkthrough/`, and writes the steps into the page between its `<!-- walkthrough -->` markers (a "The whole puzzle, step by step" section, added at the end the first time).

`make -C tests golden` prints the golden hashes: after a deliberate change to the generator, pin the new ones in `test_determinism` (and know that every board's daily puzzles change with the firmware). `./tests/sudoku_tests hints` runs only the tests whose name contains "hints". Code that touches LVGL or ESP-IDF (the screens, `sudoku.db`) isn't covered: that is still checked on the board, with devctl.

The docs' lists of variants (the links in the README and the Puzzles page, New puzzle's tabs, the `variant` numbers in `sudoku.db`, the Statistics rows and records, the counts) are written from the code by `python3 tools/doc_lists.py` (`make doc-lists`): each sits between `<!-- gen:NAME -->` and `<!-- /gen:NAME -->` markers, and everything between them is replaced. It reads `VARIANT_NAMES`, New puzzle's `GEN_CAT_VARS`, Learn's `LESSONS`, `STATS_KIND_NAMES` and `REC_FAST`. `--check` (run by `make test` and CI) changes nothing and fails when a list is out of date, or when a hand-written one misses a variant: its page, its row in the [variants table](variants/README.md), its entry under the Puzzles page's "Variants by category". After adding a variant: write those three, then `make doc-lists`.

## Puzzle generation speed

How long **New puzzle** takes on the board, measured with devctl's `genbench` ([Remote control](devctl.md)): `python3 tools/devctl.py --port /dev/ttyACM1 "genbench all all 10"`. Ten puzzles of each variant and level, from fixed seeds (the same every run, so two builds compare puzzle for puzzle), each on the worker core like New puzzle, the CPU at 360 MHz. Measured 2026-11-21 on the Waveshare 4B board (pre-v3 ESP32-P4 silicon), firmware `0ce035d` (the generator as committed there); the whole run takes about 5 minutes.

Each cell: average / slowest time in ms (average givens in brackets). Every one of the 780 puzzles came out at the level asked for. Arrow, Renban, German Whispers, Skyscraper and Little Killer were added later (2026-11-21, the same way). Kids 4x4 has no Hard or Expert, Product Killer no Expert (`sudoku_top_level()`: genbench leaves them out). Palindrome, Region Sum Lines, X-Sums, Zipper Lines, Frame, Between Lines, Entropic Lines, Modular Lines, Center Dot, Outside Sudoku, Rossini and Diagonal Non-Consecutive were added on 2026-11-22, the same way, and so were Dutch Whispers, Parity Lines and Slow Thermo, then Fortress and Argyle (later that day); Zipper, Between, Entropic and Modular Lines were re-measured once their lines stopped crossing and they dug logic-first (their puzzles changed; Between Hard went from 3.6 s to 0.3 s), and Frame after the solver's rule checks became one bitmask (see below).

| Variant | Easy | Medium | Hard | Expert |
|---|---|---|---|---|
| Classic | 5 / 10 (38) | 69 / 172 (27.8) | 441 / 998 (27.5) | 90 / 209 (27.8) |
| X-Sudoku | 5 / 10 (37.7) | 171 / 322 (22.8) | 283 / 507 (21.9) | 235 / 469 (21.2) |
| Mini 6x6 | 0 / 1 (16.2) | 2 / 3 (11.4) | 1052 / 2664 (10.8) | 41 / 125 (11.4) |
| Hyper | 62 / 188 (38.3) | 233 / 459 (21.5) | 343 / 764 (20.6) | 373 / 697 (20.2) |
| Jigsaw | 297 / 1028 (38.1) | 346 / 767 (23.9) | 527 / 867 (23.2) | 1113 / 3147 (22.6) |
| Killer | 46 / 136 (10.8) | 498 / 1179 (4.9) | 1033 / 2147 (9.5) | 1630 / 4316 (8.8) |
| Anti-Knight | 12 / 23 (34.7) | 281 / 453 (19.1) | 442 / 953 (19.9) | 405 / 539 (17) |
| Even-Odd | 6 / 12 (32.2) | 57 / 199 (20.1) | 183 / 374 (20.5) | 192 / 388 (19.4) |
| Consecutive | 19 / 38 (14) | 300 / 486 (6.6) | 639 / 1828 (5.9) | 366 / 587 (3.1) |
| Thermo | 8 / 17 (29) | 86 / 194 (21.4) | 416 / 1431 (16.8) | 331 / 603 (16.8) |
| Sandwich | 312 / 799 (26.2) | 208 / 433 (20.9) | 2438 / 4351 (21.9) | 2081 / 2725 (14.8) |
| Kids 4x4 | 0 / 0 (8.8) | 0 / 0 (4.4) | – | – |
| Anti-King | 7 / 15 (34.6) | 94 / 171 (23.7) | 326 / 1123 (22.7) | 191 / 301 (21.2) |
| Non-Consecutive | 1020 / 3613 (25.4) | 1045 / 2236 (14.4) | 3376 / 8363 (15) | 1803 / 3626 (11.3) |
| Disjoint Groups | 7 / 18 (33.8) | 43 / 101 (21.3) | 168 / 526 (20.4) | 119 / 311 (20.5) |
| Asterisk | 6 / 12 (35.7) | 93 / 186 (24.8) | 337 / 971 (24.3) | 186 / 412 (23.7) |
| Kropki | 28 / 35 (15.6) | 116 / 146 (2.7) | 352 / 864 (2.4) | 189 / 377 (0) |
| XV | 15 / 21 (23.9) | 133 / 176 (4.6) | 302 / 740 (3.2) | 1743 / 5503 (3.8) |
| Greater-Than | 7 / 10 (18.5) | 24 / 35 (4.2) | 197 / 538 (3.4) | 489 / 751 (3.8) |
| Quadruple | 9 / 13 (29.4) | 72 / 92 (13.3) | 204 / 359 (9) | 600 / 1975 (7.4) |
| Arrow | 9 / 11 (29.6) | 320 / 551 (18.5) | 518 / 1733 (16.2) | 497 / 770 (14.5) |
| Renban | 9 / 19 (30.6) | 174 / 248 (18.8) | 525 / 943 (17) | 477 / 721 (14.9) |
| German Whispers | 9 / 18 (29.7) | 261 / 627 (14.6) | 991 / 1795 (13.2) | 564 / 1191 (11.4) |
| Skyscraper | 38 / 121 (29.9) | 159 / 235 (22.2) | 677 / 1665 (22.8) | 304 / 828 (21.3) |
| Little Killer | 15 / 29 (29.7) | 471 / 692 (20.7) | 1102 / 2132 (18.8) | 1225 / 1638 (16.6) |
| Palindrome | 11 / 20 (29.3) | 284 / 449 (15.2) | 905 / 2445 (13) | 756 / 1250 (12.2) |
| Region Sum Lines | 21 / 47 (29.7) | 403 / 810 (20.1) | 1070 / 1731 (18) | 1206 / 1780 (15.4) |
| X-Sums | 27 / 48 (29.7) | 314 / 591 (11.3) | 1181 / 3082 (14.7) | 875 / 1594 (11.6) |
| Zipper Lines | 12 / 21 (29.2) | 86 / 97 (15.5) | 186 / 490 (12.6) | 946 / 1088 (12.9) |
| Frame | 15 / 27 (30) | 112 / 230 (15.1) | 641 / 1895 (17.3) | 262 / 790 (13.3) |
| Between Lines | 17 / 31 (29.8) | 90 / 116 (21.2) | 302 / 550 (19.7) | 1362 / 4071 (20.6) |
| Entropic Lines | 15 / 27 (30) | 85 / 129 (18.6) | 223 / 411 (15.4) | 829 / 1731 (15.9) |
| Modular Lines | 13 / 21 (29.7) | 81 / 141 (18.4) | 192 / 387 (16.1) | 905 / 2322 (14.5) |
| Center Dot | 9 / 20 (35.7) | 79 / 179 (26.8) | 333 / 556 (26) | 242 / 595 (24.6) |
| Outside Sudoku | 37 / 68 (30.1) | 117 / 185 (16.4) | 1406 / 3822 (18.2) | 1360 / 4978 (17.7) |
| Rossini | 21 / 36 (30.2) | 168 / 496 (21.9) | 788 / 1551 (21.4) | 255 / 685 (20.7) |
| Diagonal Non-Consecutive | 274 / 595 (32.2) | 512 / 823 (16.8) | 798 / 1675 (16.1) | 839 / 1044 (14) |
| Dutch Whispers | 12 / 24 (29.1) | 271 / 661 (17.2) | 735 / 1191 (15.5) | 713 / 1717 (15) |
| Parity Lines | 9 / 11 (30.1) | 187 / 384 (19.7) | 784 / 2131 (18.2) | 754 / 2497 (17.7) |
| Slow Thermo | 11 / 23 (29.9) | 188 / 496 (21.8) | 696 / 1934 (17.6) | 535 / 1216 (17.7) |
| Fortress | 13 / 38 (27.9) | 82 / 148 (19.4) | 212 / 433 (18) | 1005 / 1732 (17.8) |
| Argyle | 673 / 1164 (34.9) | 472 / 753 (21.3) | 758 / 1110 (19) | 944 / 1184 (17.1) |
| Nabner | 20 / 45 (29.5) | 73 / 92 (22.5) | 182 / 342 (20.6) | 438 / 527 (18.7) |
| Numbered Rooms | 26 / 52 (30.1) | 382 / 856 (13.9) | 1147 / 2591 (16) | 1081 / 3165 (16.6) |
| Sum Skyscrapers | 25 / 69 (29.6) | 154 / 361 (21.8) | 548 / 1486 (23.3) | 822 / 2397 (16.5) |

Nabner, Numbered Rooms and Sum Skyscrapers were added on 2026-11-23 and measured the same way; all 120 came out at the level asked for.

| Variant | Easy | Medium | Hard | Expert |
|---|---|---|---|---|
| Lockout Lines | 14 / 19 (30.3) | 77 / 102 (18.8) | 187 / 458 (16.6) | 1570 / 3437 (16.8) |
| Sumless Killer | 49 / 102 (27.8) | 395 / 1635 (24.7) | 292 / 731 (26.3) | 119 / 273 (25.3) |
| Double Arrow | 11 / 13 (30.2) | 78 / 95 (19.8) | 218 / 350 (18.2) | 1172 / 2063 (15.6) |

Lockout Lines, Sumless Killer and Double Arrow were added on 2026-11-23 too, measured the same way; all 120 came out at the level asked for.

| Variant | Easy | Medium | Hard | Expert |
|---|---|---|---|---|
| Diagonal Consecutive | 11 / 14 (24.1) | 405 / 686 (7.8) | 1186 / 4528 (7.7) | 590 / 900 (5.4) |
| 10 Lines | 12 / 22 (29.7) | 100 / 159 (17.2) | 156 / 409 (14.9) | 1806 / 2821 (13.6) |
| Girandola | 6 / 11 (36.6) | 86 / 155 (25.2) | 214 / 416 (23.8) | 198 / 300 (24) |
| 159 Sudoku | 19 / 41 (31.9) | 126 / 216 (15.7) | 447 / 1195 (15.5) | 288 / 728 (13.8) |
| Product Killer | 23 / 27 (9.5) | 86 / 128 (2.7) | 3988 / 6602 (3.4) | (none) |
| Extra Regions | 23 / 51 (28.4) | 197 / 505 (23.5) | 425 / 824 (25.9) | 271 / 626 (23.6) |
| Anti-Diagonal | 45 / 149 (30.5) | 147 / 259 (22.8) | 641 / 1464 (21.7) | 489 / 964 (18.1) |
| Pill Arrows | 12 / 15 (29.7) | 86 / 116 (17.1) | 124 / 164 (17.4) | 1262 / 1586 (15) |
| Odd/Even Skyscrapers | 46 / 224 (30.3) | 146 / 249 (24.9) | 671 / 1828 (24.6) | 403 / 1478 (21.6) |
| Chess Sudoku | 20 / 31 (33) | 211 / 409 (14.2) | 519 / 1391 (13) | 488 / 716 (10.5) |
| Magic Square | 13 / 31 (31.8) | 39 / 60 (24) | 664 / 1823 (23.4) | 591 / 943 (22.6) |
| Average Lines | 12 / 28 (30.1) | 72 / 82 (18.3) | 141 / 232 (16.5) | 773 / 994 (13.8) |
| Dutch Flatmates | 157 / 438 (37.3) | 337 / 642 (22.6) | 808 / 2505 (22) | 644 / 1654 (20.6) |
| Mathrax | 9 / 15 (29.7) | 92 / 119 (10) | 195 / 436 (6.7) | 1089 / 2256 (4.8) |
| Point Symmetry | 21 / 47 (32.8) | 128 / 162 (12.2) | 827 / 1301 (12.4) | 121 / 214 (12.5) |
| Before Nine | 29 / 73 (29.3) | 143 / 198 (22.7) | 584 / 1198 (24.2) | 943 / 2103 (14.5) |
| Quadro | 22 / 103 (37.4) | 232 / 661 (25.9) | 622 / 1181 (25.7) | 419 / 782 (25) |
| Anti-Queen 9s | 374 / 1182 (37.5) | 267 / 762 (25.6) | 1828 / 4448 (25.6) | 901 / 2038 (24.7) |
| Next to Nine | 22 / 27 (29.6) | 123 / 181 (20.5) | 385 / 800 (22.4) | 1531 / 4773 (10) |
| Clone Sudoku | 135 / 1242 (31.8) | 211 / 585 (18.6) | 1062 / 2642 (15.5) | 551 / 1029 (13.6) |
| Search Nine | 18 / 35 (31.8) | 95 / 156 (14.8) | 1002 / 1829 (16.7) | 504 / 1095 (14.6) |
| Battlefield | 27 / 36 (29.5) | 147 / 228 (22.6) | 639 / 1780 (22.8) | 3333 / 8178 (11.6) |
| Sequence Lines | 17 / 24 (29.5) | 89 / 110 (14.4) | 192 / 589 (11.8) | 1463 / 2111 (10.9) |
| Battenburg | 15 / 42 (32) | 314 / 638 (19) | 776 / 2108 (18.9) | 555 / 1574 (17.8) |
| Mini 8x8 | 3 / 4 (28.6) | 12 / 15 (22.4) | 293 / 1176 (21.8) | 115 / 278 (21.8) |
| Jigsaw 7x7 | 40 / 121 (22.9) | 28 / 73 (13.1) | 115 / 302 (11.6) | 138 / 429 (11.1) |
| Jigsaw 6x6 | 11 / 82 (17.0) | 6 / 10 (9.8) | 61 / 262 (8.4) | 45 / 153 (8.0) |
| Jigsaw 8x8 | 90 / 242 (28.8) | 142 / 250 (17.6) | 194 / 473 (15.8) | 390 / 1150 (16.0) |
| Weak Palindrome | 17 / 57 (30.8) | 241 / 695 (21.6) | 482 / 1353 (20.9) | 471 / 877 (19.5) |
| Calcudoku Killer | 46 / 78 (8.9) | 272 / 768 (4.2) | 898 / 1796 (6.2) | 4253 / 10891 (6.3) |
| Jigsaw 5x5 | 13 / 56 (11.6) | 17 / 37 (6.3) | 66 / 317 (5.6) | 52 / 115 (5.6) |
| Prime Sudoku | 9 / 26 (31.1) | 41 / 71 (21.5) | 181 / 392 (18.7) | 214 / 567 (19.5) |
| Count Circles | 16 / 22 (32.0) | 108 / 268 (21.7) | 439 / 950 (22.2) | 110 / 302 (21.1) |
| Kropki Lines | 14 / 18 (30.2) | 99 / 126 (14.9) | 240 / 471 (12.2) | 1785 / 3202 (10.3) |
| Difference Dots | 23 / 29 (19.4) | 128 / 164 (4.9) | 219 / 455 (5.1) | 684 / 979 (3.1) |
| High-Low | 6 / 7 (31.0) | 39 / 64 (19.7) | 113 / 250 (19.5) | 168 / 399 (19.2) |
| Toroidal Sudoku | 889 / 2063 (34.4) | 865 / 2001 (18.0) | 2505 / 7112 (22.6) | 4062 / 15359 (21.9) |
| Local Min/Max | 11 / 17 (27.5) | 72 / 89 (17.1) | 180 / 390 (18.6) | 437 / 1409 (19.0) |
| Miracle | 207 / 368 (12.9) | 612 / 1251 (7.0) | 1632 / 3473 (7.7) | 795 / 1503 (4.6) |
| Same Difference Lines | 20 / 40 (29.4) | 72 / 84 (18.4) | 182 / 311 (14.8) | 1337 / 2360 (14.4) |
| Product Dots | 13 / 23 (25.3) | 60 / 67 (3.8) | 674 / 1305 (9.5) | 4656 / 9543 (17.6) |
| Anti-XV | 192 / 772 (27.3) | 254 / 537 (18.1) | 347 / 768 (17.1) | 1230 / 1872 (15.5) |
| Jigsaw X | 2960 / 9531 (37.8) | 1226 / 2685 (20.3) | 1651 / 4723 (19.8) | 4325 / 14671 (18.0) |
| Ratio Dots | 22 / 29 (17.6) | 63 / 72 (4.2) | 452 / 995 (8.6) | 5429 / 16360 (16.5) |
| Percent Sudoku | 94 / 454 (37.3) | 311 / 457 (22.5) | 384 / 631 (20.9) | 417 / 1017 (20.0) |
| Clockface | 16 / 31 (31.8) | 1766 / 3028 (16.1) | 3767 / 7986 (15.0) | 2966 / 6566 (14.9) |
| Doublers | 624 / 2322 (12.3) | 2450 / 5509 (7.6) | 3825 / 9865 (10.2) | 2223 / 5066 (8.4) |

Dutch Flatmates and Mathrax were added on 2026-11-24, measured the same way (`genbench 60`, `genbench 61`: "dutch" matches Dutch Whispers too); all 80 came out at the level asked for. Mathrax's circles do most of the work: Hard and Expert keep only a few givens. Point Symmetry and Before Nine came the same day (`genbench 62`, `genbench 63`), all 80 on level. Point Symmetry is dug a cell at a time rather than in mirrored pairs (dug in pairs, its rule only ever linked two empty cells, and two thirds of its Medium and Hard puzzles were no harder without it); each given then hands over its mirror, so it keeps about 12 givens. Quadro and Anti-Queen 9s came after (`genbench 64`, `genbench 65`), all 80 on level; Anti-Queen 9s Hard is among the slower (1.8 s, up to 4.4 s): its full grids need a fill whose 9s never share a diagonal. Next to Nine and Clone Sudoku came next (`genbench 66`, `genbench 67`), all 80 on level. Next to Nine Expert is the slowest of the two (1.5 s, up to 4.8 s), keeping about 10 givens. Clone Sudoku picks its areas first and then needs a full grid that clones them, which some layouts take many tries to find (Easy up to 1.2 s). Search Nine came last that day (`genbench 68`), all 40 on level. Its arrows give a lot away: Medium already keeps about 15 givens. Hard is the slowest of its levels (1 s, up to 1.8 s): few digs come out exactly Hard. Battlefield followed (`genbench 69`), all 40 on level, but its Expert is among the slowest (3.3 s, up to 8.2 s): a clue only bites once a line's end digits are nearly known, so the uniqueness checks while digging search wide, and 80 % of the time goes to `is_gen_bf_line_ok()`, called some 20 million times for ten Expert puzzles on the PC. It looks up the e smallest and largest free digits in a table (`s_bf_lo`, `s_bf_hi`) and adds the overlap or gap from prefix sums, 40 % faster than counting them; a one-pass version for all of a cell's digits at once was slower (the per-digit check stops at the first first-and-last pair that works), and caching results didn't help. Giving Hard and Expert more clues made them slower still: the digger then takes out more givens. Sequence Lines and Battenburg came after (`genbench 70`, `genbench 71`), all 80 on level and none over 2.2 s; two digits on a sequence line fix the rest, so it keeps about 11 givens from Hard on. Mini 8x8 (`genbench 72`) came last, all 40 on level; like Mini 6x6, its Hard is the slow level (few digs come out exactly Hard on a small board). Jigsaw 7x7 (`genbench 73`) followed, all 40 on level; its Easy is the slowest level only because a new region map comes every four tries, each drawn again while a region stays row-like. Jigsaw 6x6, Jigsaw 8x8, Weak Palindrome and Calcudoku Killer came on 2026-11-25 (`genbench 74` to `genbench 77`), all 160 on level. Weak Palindrome's lines are made like Palindrome's but never cross themselves or each other corner to corner. Calcudoku Killer Expert is among the slowest (4.3 s, up to 10.9 s): with only about six givens, its cages' four signs have to do nearly all the work, and few digs come out exactly Expert. Jigsaw 5x5, Prime Sudoku and Count Circles came on 2026-11-28 (`genbench 78` to `genbench 80`), all 120 on level. Jigsaw 5x5's regions start from its rows, as Jigsaw 7x7's do; with 25 cells an attempt is cheap, so Hard and Expert get up to 4000 of them, though ten of each took 66 ms on average. Count Circles Hard is the slowest of the three (0.4 s, up to 1 s): its fewer circles leave more to the uniqueness checks. Kropki Lines, Difference Dots and High-Low came the same day (`genbench 81` to `genbench 83`), all 120 on level. Kropki Lines Expert is the slowest of the three (1.8 s, up to 3.2 s): a magenta line rules out few digits until a neighbour is placed, so the uniqueness checks search wide. Difference Dots keeps very few givens from Medium on (3 to 5), like Kropki: every pair 1 apart has its dot, so a missing dot says something too, and 2-4 % of the other pairs show their difference. Toroidal Sudoku was added on 2026-11-29 (`genbench 84`), and 39 of its 40 puzzles came out at the level asked for (one Hard came out easier). It takes about three times as long as Jigsaw (0.9 s Easy, 4 s Expert, up to 15 s): the wrap-around regions are traded under a torus connectivity check, and more of the maps are slow to fill. Local Min/Max came the same day (`genbench 85`), all 40 on level and about as fast as Fortress: its maxima and minima act as Greater-Than signs, which the grader already reads cheaply. Miracle, Same Difference Lines and Product Dots came on 2026-12-03 (`genbench 86` to `genbench 88`), all 120 on level. Miracle is Chess Sudoku with Non-Consecutive's rule: few full grids fit all three rules, so its grids take a bounded fill (as Chess Sudoku's do), and Expert keeps only about 5 givens. Same Difference Lines are made like Sequence Lines' (never crossing); a line's distance isn't given, so its rule tries each of the eight distances (`sudoku_samediff_allow()`). Product Dots shows fewer dots the harder the level (30, 18, 12 and 8 % of the pairs): with more of them, Expert's uniqueness checks searched wider (on the PC, 12 % took four times as long as 8 %), and Expert is still among the slowest (4.7 s, up to 9.5 s). Its products (up to 72) don't fit the 4-bit edge marks, so `sudoku_geom_t.edge` keeps 8 bits a side now, and its dots have a table of their own (`s_prod_pair`). Anti-XV, Jigsaw X and Ratio Dots came on 2026-12-04 (`genbench 89` to `genbench 91`), 119 of 120 on level (one Jigsaw X Expert came out easier). Anti-XV is XV's board with no marks (its edge rule does all the work), so it needs a bounded fill like Non-Consecutive's. Jigsaw X is a Jigsaw with both diagonals as units: many region maps can't take the diagonals, and each such map costs four tries, so it gets at least 400 tries (with 60, Easy failed 3 times in 10 on the PC); a cell may now see 40 others (`peers[81][40]`, was 32). Its Easy and Expert are slow on the board (3 s and 4.3 s on average, up to 15 s, like Toroidal Sudoku's). Ratio Dots first showed every possible dot, like Kropki, but then Medium kept no givens and Hard and Expert were never reached; it now shows 70, 50, 35 and 25 % of them by level, no dot saying nothing. Expert is the slowest of the three (5.4 s, up to 16.4 s); on the PC 25 % was the fastest Expert share (20 %: as fast but more givens, 30-40 %: slower). Percent Sudoku and Clockface came later that day (`genbench 92`, `genbench 93`), all 80 on level. Percent Sudoku is Hyper with only two of its windows plus the anti-diagonal, and as fast. Clockface shows every circle the solution has (about 19 of the 64 corners, roughly 30 %); no circle says nothing, since most blocks go round neither way. Its Hard is the slowest level (3.8 s, up to 8 s): a circle rules out few digits until two of its cells are known. Doublers came on 2026-12-05 (`genbench 94`), all 40 on level. Its doublers are hidden, so it has a search of its own (`search_dbl()`): each cell takes a digit and is a doubler or not, a cage's bounds allow for the doublers it may still get, and a row, column or box that can no longer get one ends the branch. A full grid whose sums leave its doublers two ways is thrown away. Its first measure was slow (Medium 6.5 s, up to 25 s): Medium dug to about 6 givens and every attempt stopping above Killer's Easy line of 8 counted for nothing. Easy now keeps 10 givens or more (`gen_easy_min_clues()`), and the uniqueness checks while digging stop after 3000 nodes (Killer's 6000), which on the PC was faster at every level for about 1.5 more givens on Expert. Hard is now the slowest level (3.8 s, up to 9.9 s). Measuring them showed generation on the board had slowed down five to twenty times since the 3D maze's trail (the same puzzles: Ratio Dots Hard 2.7 s instead of 0.45 s). The maze's tables, some 25 KB of internal RAM, left no free internal block of 16 KB, so every generator task's stack (16 KB) went to the LP RAM at 0x50108000, which the HP cores reach slowly and uncached. The tables now come from malloc (PSRAM) while the saver runs (`maze3d_start()`, `maze3d_free()`), with no loss of speed (15 fps); a stack placed in LP RAM shows in `heap 1` as the region at 0x501080a0 in use.

159 Sudoku, Product Killer and Extra Regions (2026-11-23), measured the same way; all on level. Product Killer Hard is slow because few cage layouts come out exactly Hard (about 19 tries a puzzle): products give a lot away. Its cage rule looks every "k different digits multiplying to p" up in a sorted list of the 512 sets of digits (`s_prod_sets`), one search for all nine digits: asked one digit at a time, by a small search, it took 1.7 s on the PC instead of 0.2 s.

Diagonal Consecutive, 10 Lines and Girandola were added on 2026-11-23 too, measured the same way (`genbench 48`, `genbench 49`: "10" would be variant 10, Sandwich); all 120 came out at the level asked for. 10 Lines Expert was among the slowest at first (5.3 s, up to 7.6 s): 73 % of the time went to `sudoku_ten_allow()`, the rule that tries every way to split a line, called about 3 million times a puzzle on the PC. Worked out with bit shifts (a digit's step moves every running sum at once) instead of a loop per sum, it takes a third of the time (1.8 s, up to 2.8 s) for the same puzzles. Its loops go digit by digit on purpose: `__builtin_ctz()` is a library call (`__ctzsi2`) on the board's RISC-V core.

Most take well under a second. The slow ones (seconds) are the variants whose rules prune the search least, at the levels where a puzzle has to be dug close to its minimum: Non-Consecutive (Hard up to 8.4 s), XV Expert (up to 5.5 s), Between Lines Expert (up to 4.1 s), Killer Expert (4.3 s), Sandwich Hard (4.2 s), Jigsaw Expert and Non-Consecutive Easy (3 s). The generator yields now and then (`sudoku_gen_yield`), so even those don't trip the task watchdog (5 s on core 0's idle task), which a 15 s Greater-Than Expert once did. The solver's innermost function, `grid_free()` in `src/gen_solver.c`, runs for every cell at every step of every search: keep it lean. The board's RISC-V core has no ctz, clz or popcount instruction: `__builtin_ctz()` and the like become library calls (`__ctzsi2` ...). The solver counts and finds digits in its masks by table instead (`src/gen_bits.h`, 3 KB in flash; `tests/test_main.c` checks every entry), which made the whole search 5-14 % faster on the board (Non-Consecutive Hard 3.62 s to 3.38 s, German Whispers Hard 1.16 s to 0.99 s, measured on the same firmware with and without; a shift-and-add version without tables was far slower). X-Sums, Lockout Lines and Rossini keep a copy in RAM (`s_mask_lo` ...), as measured. On 2026-11-23 the slowest rules were also reworked, each giving the same puzzles (`docs/variant-examples.sdx` unchanged byte for byte):

| Rule | What changed | Board, before → after |
|---|---|---|
| X-Sums | the first digits a clue allows, a 46-entry table instead of worked out 17 million times a puzzle | Hard 3.0 → 1.2 s (worst 7.9 → 3.1 s) |
| 10 Lines | every running sum moved at once by a bit shift, both ways along the line | Expert 5.3 → 1.8 s |
| Rossini | a rising or falling arrow answered directly from the other cells' smallest and largest digits, not by trying every three | Hard 1.8 → 0.8 s |
| German, Dutch Whispers, Nabner | "k or more from some digit of a neighbour" is one range from its smallest and largest digit, not a 9 x 9 loop | German Hard 1.8 → 1.0 s, Dutch Expert 1.3 → 0.7 s, Nabner Expert 0.8 → 0.4 s |
| Between Lines, Lockout Lines | for each low end, the most (or least) the other end can be, worked out once, not all 81 pairs against the line | Between Expert 1.7 → 1.4 s, Lockout Expert 2.0 → 1.6 s |
| XV, Kropki, Greater-Than | a filled neighbour looked up directly, not through a loop over its one digit | no change measured on the board | Which rules a board has beyond its units is worked out once per search (`grid_t.rules`, a bitmask); `grid_free()` tests that word, not the board's flags (the board is in PSRAM on the board, its flags far apart: a cache miss each), and returns at once for a board without extra rules. With a dozen flags tested instead, Classic got 45 % slower on the board (2026-11-22). Big rule code goes in a function of its own (`group_line_allow()`): inside `gen_line_allow()` the Entropic and Modular case made every other line kind 15-20 % slower. The averages are also `GEN_EXPECT_MS` in `src/ui_newpuzzle.c`, which the New puzzle dialog's progress bar is estimated from: update it with the table. Re-run `genbench` (or just the variant changed: `genbench xv expert 20`) after any generator change and compare; the PC tests check that the puzzles are right, this checks that they're quick.

## The UI files

A screen is `ui_<name>.c` (LVGL) and, for its logic, `<name>_core.c` (plain C). Variables are `static` in their owner and reached through accessors declared in `src/ui_internal.h`; there are no `extern` variables in `src/`. How it all fits together, and how to add a screen: [UI structure](internals/ui-structure.md).

## Internal RAM

The P4's 768 KB of internal RAM is the tight resource: `setup()` sends every `malloc()` of 4 bytes or more to PSRAM, and big buffers of your own go there too (`MALLOC_CAP_SPIRAM`). Check with devctl `heap 1`: about 120 KB free and a 45 KB largest block at Home is normal (December 2026). Who needs internal RAM, the big buffers and the rules: [Memory](internals/memory.md). What runs on which core: [Tasks and cores](internals/tasks.md).

## Layout

```
esp32p4_sudoku.ino      setup/loop
src/ui_sudoku.c         the UI's start-up: the card and sudoku.db read, the settings applied, the screens and timers
src/ui_notice.c         notices: a banner for a while, or one that stays while something runs (a file from the computer)
src/ui_saver.c          the screen saver: the dim clock, dark, power saving, the waking tap
src/ui_saver_analog.c   the analog clock screen saver: an LVGL scale as the face, the hands each second
src/ui_saver_rain.c     the digital rain screen saver: digit tiles drawn once, the changed cells copied
src/ui_saver_pic.c      the savers' full-screen picture in PSRAM: flushed from the cache, redrawn in parts; a second
                        picture to paint on a worker and swap in; the pen (lines, redraw by tiles)
src/ui_saver_attractor.c the strange attractor screen saver: points plotted, their pixels repainted
src/ui_saver_boids.c    the boids screen saver: trails erased and drawn, only the changed tiles redrawn
src/ui_saver_lissajous.c the Lissajous screen saver: the figure and its beam erased and drawn with the pen
src/ui_saver_pendulum.c the double pendulum screen saver: its trail, rods and bobs erased and drawn with the pen
src/ui_saver_stars.c    the starfield screen saver: each star's streak erased and drawn with the pen
src/ui_saver_fluid.c    the liquid mixing screen saver: a worker task steps the liquid and hands over its colours;
                        each frame draws the newest, scaled up; a fresh tank every 100 s
src/ui_saver_ripple.c   the water ripples screen saver: a worker task steps the waves and shades the pool;
                        each frame doubles the newest picture's pixels
src/ui_saver_galaxy.c   the galaxy collision screen saver: each star's dot erased and drawn with the pen; fades
                        between meetings
src/ui_saver_ising.c    the Ising magnet screen saver: the sweeps due by the clock, the spins they flipped drawn
                        with the pen
src/ui_saver_cloth.c    the cloth screen saver: a puzzle's grid lines and stroked digits mapped through the
                        cloth, shaded by the light, back then front, erased and drawn with the pen
src/ui_saver_maze3d.c   the 3D maze screen saver: each panel material's colour fogged and faded, the strips
                        fogged less, the exit's yellow pulse; a worker task moves the walk on and casts each
                        picture into the second picture while the first shows, the timer swaps them
src/ui_saver_snake.c    the snake screen saver: the grid and snake drawn in one object (striped segments joined
                        by bands, the head's eyes; only the changed cells redrawn), the fruit and vegetable emoji popping up,
                        faster as it grows, gold when full, then a new snake
src/ui_saver_hourglass.c the hourglass screen saver: the grains as 4 px squares in their layers' shades, the
                        glass, plates and posts; the changed cells drawn with the pen; drained, turned over as
                        the clock's next minute begins
src/ui_saver_galton.c   the Galton board screen saver: shaded ball and peg sprites, the board and settled balls
                        in a background picture, the moving balls' boxes put back from it and drawn again
src/ui_saver_viz.c      the music visualizer screen saver: a task reads the microphones into a ring (Gibberlink
                        and the Spectrum analyzer paused meanwhile); the painter takes the latest sound for each
                        picture, and the PPA scales it up three times into the screen's
src/ui_saver_mandel.c   the Mandelbrot screen saver: a worker task makes the next level while the shown one is
                        scaled up frame by frame; the zoom keeps the worker's pace; fades between dives
src/ui_saver_automata.c the cellular automata screen savers (Game of Life, Brian's Brain, Langton's ant and the
                        rest): each rule's colours, the dots whose key changed drawn with the pen
src/saver_automata_core.c cellular automata without LVGL: Generations (Life-like), cyclic, excitable, forest-fire
                        and Langton's ant rules; restarts when one dies out, settles or grows quiet
src/ui_saver_automata3d.c the 3D cellular automata screen savers: the turning cube's visible cells sorted far
                        to near by depth buckets and painted as bevelled blocks
src/saver_automata3d_core.c 3D cellular automata without LVGL: Generations rules (6 or 26 neighbours) in a walled
                        32^3 cube, each starting again when it ends
src/saver_stars_core.c  a starfield without LVGL: stars nearer each step, projected, back far away once past;
                        the speed's waves and the view's roll
src/saver_fluid_core.c  liquids mixing without LVGL: Stam's stable fluids on a 96x96 grid (advection, vorticity
                        confinement, a Gauss-Seidel pressure solve), the dyes moved with MacCormack (sharp
                        edges), the spoons; the colours scaled up smoothly
src/saver_ripple_core.c water ripples without LVGL: the wave equation on two integer height fields (360x360),
                        raindrops and stones; the tiled floor refracted by the slope, glints
src/saver_galaxy_core.c two galaxies colliding without LVGL: two cores on a parabola (softened gravity, friction
                        when close), disks of test stars, leapfrog; the turning 3D view
src/saver_ising_core.c  the Ising model without LVGL: 180x180 spins, Metropolis checkerboard sweeps (thresholds
                        for the two energy rises), the temperature's cycle, the flipped spins listed
src/saver_cloth_core.c  cloth without LVGL: 28x28 particles, Verlet steps, Jakobsen relaxation (threads, shear,
                        bend; no square roots), tethers to the pins, the wind on the normals; the perspective view
src/saver_maze3d_core.c a 3D maze without LVGL: a backtracker or Prim's maze on a block map, the exit at the
                        farthest dead end (BFS), the right-hand walk eased, a ray cast per two columns (DDA),
                        a 64x64 panel texture of materials stepped down each wall slice (far walls flat), the
                        trail of blocks walked drawn as footprints (projected, their boxes cast onto the floor),
                        a ceiling light and floor pool over each cell (ceiling and mirrored floor rows cast together)
src/saver_snake_core.c  the snake screen saver without LVGL: a Hamiltonian cycle over the grid (the top row, a
                        zigzag, back up the first column), shortcuts along it toward the fruit that keep free
                        cells before the tail, the fruit at a random empty cell, the cells each step changes
src/saver_hourglass_core.c an hourglass without LVGL: a falling sand automaton (from the bottom row up, a left
                        cell shut until the next step) in a smoothstep glass no shallower than 45 degrees; turned
                        over by mirroring the rows; the cells each step changes
src/saver_galton_core.c a Galton board without LVGL: balls under gravity, a coin toss and a hop at each row's
                        first peg, steered into packed places in their bins; held, emptied, again; the bell curve
src/saver_viz_core.c    a music visualizer without LVGL: the sound's waveform (from a zero crossing, its scale
                        following the music), spectrum bands and beats; a feedback picture (240x240) warped
                        through a mesh, dimmed, the sound drawn over it; four looks blending into each other
src/saver_mandel_core.c a Mandelbrot zoom without LVGL: levels (keys) each twice as deep, a quarter of each from
                        the one before, inside spots skipped; the autopilot; a frame scaled from a key; past
                        level 10, perturbation: the middle in 128-bit fixed point (Q5.123), its orbit worked
                        out in that, each pixel's difference from it in floats, rebasing
src/saver_pendulum_core.c a double pendulum without LVGL: the equations of motion stepped with RK4, the trail
src/saver_lissajous_core.c Lissajous figures without LVGL: the ratios, the drifting phase, shrinking between ratios, the beam
src/saver_boids_core.c  a flock of boids without LVGL: separation, alignment, cohesion, the edges, trails
src/saver_attractor_core.c strange attractors without LVGL: the formulas, random sets that spread, the counts
src/saver_rain_core.c   digital rain without LVGL: the columns, their speeds and trails, the flicker
src/ui_lock.c           the lock screen (Swipe or PIN) and the keypad it shares
src/ui_pin_setup.c      Settings' PIN setup: a new PIN typed twice
src/lock_core.c         the lock's PIN without LVGL: right or wrong, tries, the wait, setting a new one
src/ui_remote.c         what serial control asks of the UI: fill, state, the screen's name, what uses the card, Benchmarking
src/ui_inspect.c        devctl ui: what a finger can tap now, each target's rectangle, kind, state, text and id
src/ui_internal.h       what the UI files share: includes, macros, types, and the functions and variables used by more than one
src/ui_common.c         widgets and helpers, dialogs (make_msgbox())
src/ui_palette.c        the colours: dark and light schemes, accents, colour-blind colours; the brightness in effect
src/ui_ctx_menu.c       icon buttons and the ⋮ context menus
src/ui_player_badge.c   a player shown small: colour, dot, avatar
src/ui_game.c           the game: its state, starting and saving it, a move made, building its screen
src/ui_game_board.c     the board drawn: cells, highlights, the header and the timer
src/ui_game_controls.c  the ⋮ menu, Back, Pause, Restart, the clock's tick
src/ui_game_input.c     its input: a cell tapped, the pad (digit-first), Notes, Auto notes, Erase, Undo, Redo, Fill
src/ui_game_colors.c    a cell long pressed: its colour menu (and a Killer cage's digit sets)
src/ui_game_win.c       the Solved dialog and its confetti, the solve recorded, head-to-head
src/ui_game_layout.c    the game screen's layout for the variant and the hand (Left-handed)
src/ui_board_draw.c     the board's variant overlays: cages, marks, lines, regions, outside clues
src/game_core.c         without LVGL: the rules check (which digits break a rule, every variant), the undo history
src/ui_hints.c          the hint card and its buttons
src/ui_tour.c           the game screen's tour
src/hint_core.c         a hint's words and highlights without LVGL, from the hint engine's step
src/ui_attack.c         time attack: the run, its leaderboard, its end
src/ui_rules_card.c     the rules card: a variant's rules with a small picture
src/ui_share.c          Share (QR code), Send and receive by sound (Gibberlink)
src/ui_save_coll.c      the game's Save: in or out of a saved collection, a new collection
src/share_core.c        Share without LVGL: the QR code's text, the .sdx line sent by sound, its parts and CRC
src/ui_replay.c         the Replay screen (ui_replay_part.h)
src/ui_replay_export.c  a replay exported as an MP4: the invisible display, the progress dialog
src/ui_screenshot.c     the camera buttons and their notice
src/screenshot_core.c   the screen copied, compressed by the hardware JPEG encoder and written (a task)
src/ui_insights.c       mistake insights (Statistics)
src/ui_newpuzzle.c      New puzzle's generator: the task, its progress, the benchmark; the daily puzzle's button
src/ui_gen_dialog.c     the New puzzle dialog: variants in four tabs, the levels
src/ui_enter_puzzle.c   Enter a puzzle: typed in, checked for one solution, graded, saved
src/daily_core.c        the daily puzzle without LVGL: today's variant and level, its seed, its name
src/search_core.c       the Puzzles screen's search: does a puzzle's name, variant or level have every word
src/puzzles_search.c    the search over every puzzle (built in, generated, imported) and its results
src/canon_core.c        a puzzle's canonical hash: the same turned, mirrored or renumbered ("solved before")
src/puzzles_canon.c     the built-in puzzles' canonical hashes, worked out once (generated: make -C tests canon)
src/ui_learn.c          Learn: the lessons in tabs, the search for a lesson's puzzle (on the worker core), the practice game
src/learn_core.c        Learn's lessons without LVGL: the ten techniques and a variant rule each, and the search for a position to practise one
src/ui_list.c           Puzzles: the screen, tabs, collection column, panel, grid of numbers, the ⋮ menu (ui_list_part.h)
src/ui_list_rows.c      its rows: a saved or imported collection's puzzles
src/ui_list_starred.c   its Starred: the bookmarks
src/ui_list_search.c    its search: the magnifier, the box, the results
src/ui_list_manage.c    its Export and Delete of a collection
src/ui_home_menu.c      Home's menu layout: a column, a grid, or pages
src/collections.h       the collections as data (declarations; defined in puzzles_lookup.c)
src/puzzles_lookup.c    any puzzle by its id: the generated-puzzle cache, givens, board, name; the collections
src/puzzles_core.h      Puzzles without LVGL (a header for the four parts below)
src/puzzles_select.c    the tab, the collection shown, Starred
src/puzzles_solved.c    solved counts, the panel's numbers
src/puzzles_starred.c   the starred puzzles
src/puzzles_colls.c     delete or export a collection, take a puzzle out
src/ui_home.c           Home: the clock, the menu, the solved line
src/ui_incognito.c      Incognito: the start and leave dialogs (the fresh in-memory database: stats_db.c's incognito_start / _end)
src/ui_home_week.c      Home's week: this week on the solved line, and this week against last
src/ui_continue.c       Home's Continue button: its line, its tap, a game resumed (ui_continue_part.h)
src/ui_continue_games.c the Unfinished games dialog: each game, to resume or discard
src/ui_continue_open.c  open_puzzle(): the game in progress, an unfinished one resumed, or a new start (without a card: the "Unfinished game" dialog first)
src/continue_core.c     the unfinished games without LVGL: the list, the one played last, one loaded into RAM or discarded
src/ui_stats.c          Statistics: the levels, the table, the player
src/ui_stats_chart.c    Statistics' progress chart
src/statistics_core.c   Statistics' data without LVGL: the row picked, the view (sudoku.db or RAM), totals, the chart's numbers
src/ui_settings.c       the Settings screen around its tabs, the rows' look, power off (ui_settings.h lists the tab files)
src/ui_screens.c        the screens' registry, the theme (every screen rebuilt), the Wi-Fi, System monitor and Files screens
src/ui_db_poll.c        the UI's poll of sudoku.db's results, settings reloaded from sudoku.db
src/ui_flash_busy.c     the card and the dark screen while the flash is written
src/ui_settings_network.c  Settings > Network: Wi-Fi, time zone
src/ui_settings_display.c  Settings > Display: theme, accent, brightness, screen off, lock screen, night mode
src/ui_settings_sound.c    Settings > Sound: sound effects, volume, Gibberlink
src/ui_settings_game.c     Settings > Game: timer, mistake check, no-notes, left-handed, hints, tour
src/ui_settings_data.c     Settings > Data: the tab, import, export, backup, factory reset
src/ui_settings_card.c     its microSD card row: status, Format
src/ui_settings_usb.c      its USB drive row: the card lent to a computer
src/ui_settings_update.c   its Firmware update row
src/settings_core.h     what those do, without LVGL (a header for the four below)
src/fw_update.c         firmware update from the card: update.bin into the other app slot
src/sd_card.c           the microSD card: probe and format
src/device_ops.c        factory reset, power off
src/usb_drive.c         the card lent to a computer over USB
src/ui_history.c        History: the calendar and a day's games
src/history_core.c      History's data without LVGL: the month asked for, its days' counts, the day picked
src/ui_gameplays.c      Gameplays: the pages of recorded solves
src/gameplays_core.h    Gameplays and Replay without LVGL (a header for the three parts below)
src/gameplays_list.c    the Gameplays pages and their search, opening a row's replay or video
src/plays_search_core.c the Gameplays search: the words a recorded solve is found by (player, puzzle, variant, level, day)
src/avatar_search_core.c the avatar picker's search: the emoji whose name or keywords start with every word typed
src/avatar_words.c      each avatar's name and keywords, for that search (generated: tools/gen_avatar_words.py)
src/replay_timeline.c   a move log played back: the board at any step, play times, speed
src/replay_video.c      a replay as an MP4: the file name, frames, the encoder
src/ui_trophies.c       Trophies: the screen around the tabs, the tab bar, the unlock toast (ui_trophies_tab.h)
src/ui_trophies_achievements.c   its Achievements tab
src/ui_trophies_daily.c          its Daily tab: a daily puzzle's leaderboard
src/ui_trophies_weekly.c         its Weekly tab
src/ui_trophies_records.c        its Records tab
src/trophies_core.h     the Trophies screen's data, without LVGL (a header for the four parts below)
src/trophies_dates.c    date arithmetic: a day moved, this week's Monday
src/trophies_view.c     the day and week shown: moving them, asking sudoku.db
src/trophies_results.c  sudoku.db's answers for the screen, taken (PSRAM buffers)
src/trophies_text.c     an achievement's progress, the unlock toast's text
src/ui_players.c        Players: the rows, the ⋮ menu
src/ui_name_dialog.c    the name dialog (add or rename a player; the first start)
src/ui_avatar_picker.c  the avatar picker
src/players_core.c      Players' data without LVGL calls: the list, switching, colours, avatars, add, rename, delete
src/devctl.c            serial control: screenshots, simulated touches, files, SQL (tools/devctl.py)
src/devctl_touch.c      devctl: tap, long, swipe, press, move, release
src/devctl_screen.c     devctl: shot, bench, screenoff, home, ui
src/devctl_files.c      devctl: ls, get, put, mv, rm, mkdir
src/devctl_game.c       devctl: state, fill; mini (the mini game on screen as text)
src/devctl_genbench.c   devctl: genbench
src/devctl_sql.c        devctl: sql
src/devctl_clock.c      devctl: clock (Wi-Fi connected? time set?)
src/devctl_stream.c     devctl: data to and from the host (base64 lines, CRC, compression); devctl_internal.h lists them
src/serial_port.cpp     the USB-UART port (Arduino's Serial) as C functions, for devctl.c
src/qrcode/             Project Nayuki's QR Code generator (MIT), for Share
src/store.cpp           RAM copy of the settings; reads the old NVS keys once (store_internal.h for the parts below)
src/store_stats.cpp     RAM copy of the statistics: best time, fewest mistakes, solves per puzzle
src/store_game.cpp      RAM copy of the game in progress and its move log
src/stats_db.c          sudoku.db on the microSD card: the worker task, opening, the calls the parts share
src/stats_db_*.c        its parts, one per subject: schema, prefs, players, games, solves, kinds, generated,
                        daily, rank, achievements, import, saved, history, weekly, insights, replay, records,
                        export, small, sql, canon (solves' canonical hashes), search
                        (stats_db_internal.h lists them; the game uses stats_db.h)
src/usb_msc.cpp         the microSD card as a USB drive (TinyUSB MSC)
src/sqlite/             SQLite 3.54.1 amalgamation + ESP-IDF file layer (sqlite3_esp.c)
src/opus/               libopus 1.5.2, the decoder only, fixed point (Home > Sounds; tools/vendor_opus.py, BSD-3-Clause)
src/wifi_mgr.cpp        Wi-Fi worker task (ESP-Hosted / C6), saved network, starts SNTP
src/ui_wifi.c           Wi-Fi screen: status, networks (ui_wifi_part.h)
src/ui_wifi_dialog.c    its password dialog
src/ui_file.c           Files screen: the page around its parts, the poll, shared widgets (ui_file_part.h)
src/ui_file_list.c      its list, path, count; Refresh, Up, Empty; a tap on a row
src/ui_file_dialog.c    its dialog: rename, delete into the Recycle bin, delete for good, empty the bin
src/ui_file_preview.c   its puzzle file preview + Import
src/files_core.h        what Files does on the card, without LVGL (a header for the four parts below)
src/files_folder.c      the folder shown, reading it (a worker task), its entries
src/files_names.c       protected names, a new name checked, rename, sizes, file types
src/files_trash.c       the Recycle bin: trash, restore, delete for good (a task)
src/files_preview.c     a puzzle file read, its puzzles parsed
src/gibberlink.cpp      remote control by sound: ES7210 mics -> ggwave -> devctl commands, replies by sound
src/ggwave/             ggwave 060aec7 (MIT), data over sound, vendored unchanged
src/ui_media_view.c     the Files viewer's page: the picture, the bars, swipes and taps
src/media_core.c        its decoding without LVGL: two buffers, the worker task, the page's API (media_internal.h for the parts below)
src/media_jpeg.c        a picture: JPEG (hardware decoder), scaled to fit
src/media_video.c       a video: MP4 through tinyh264, converted to RGB565 by a second task, paced, seeking
src/mp4_reader.c        MP4 index reader for the viewer: frame offsets, times, key frames, SPS/PPS
src/mp4_writer.c        MP4 writer for replay export: H.264 frames in, the index (moov) written at the end
src/video_enc.c         RGB888 frames -> the hardware H.264 encoder (colours converted by the PPA) -> mp4_writer; its allocators (PSRAM fallback)
src/build_options.h     what can be left out at build time: SUDOKU_VIDEO_EXPORT (make VIDEO_EXPORT=0: no MP4 export; building.md)
src/ui_sysmon.c         system monitor screen: the frame around its tabs, the refresh, the history timer (ui_sysmon_tab.h lists the tab files)
src/ui_sysmon_system.c   System monitor > System: chip, uptime, temperature, CPU load, network; CPU, temperature and Wi-Fi graphs
src/ui_sysmon_memory.c   System monitor > Memory: internal RAM, PSRAM, DMA; the free RAM graph
src/ui_sysmon_storage.c  System monitor > Storage: firmware, flash, NVS, microSD
src/ui_sysmon_graphics.c System monitor > Graphics: LVGL frame rate, draw times, objects, timers
src/ui_sysmon_tasks.c    System monitor > Tasks: the FreeRTOS task table, sortable
src/sysmon_core.h       the system monitor's numbers, without LVGL (a header for the seven parts below)
src/sysmon_chip.c       reset reason, uptime, chip, Ethernet MAC, task count
src/sysmon_cpu.c        CPU load per core, the temperature sensor
src/sysmon_memory.c     the heaps
src/sysmon_storage.c    flash, NVS, the microSD card's free space
src/sysmon_tasks.c      the FreeRTOS task list: the core-0 reader, CPU shares, sorting
src/sysmon_history.c    the last hour, a sample every 10 s
src/sysmon_format.c     sizes as text (B, KB, MB, GB)
src/timezones.c         IANA time zone names -> POSIX TZ rules
src/ui_palette.h        light/dark colour schemes shared by the UI files
src/sfx.c               sound effects: note tables + 4-voice mixer task (Home > Sounds mixed in first)
src/ambient_core.c      Home > Sounds without LVGL: the loops read from flash into PSRAM, the decoder task, the mix
src/ambient_install_core.c  Home > Sounds' loops installed from the card (sounds.bin into their partition, checked)
src/ui_ambient.c        Home > Sounds: the tiles, the volume dialog, Play / Pause, the credits
src/four_core.c         Games > Four in a row without LVGL: bitboards, the rules, the board's player (negamax, alpha-beta, a node budget); plain C, tested on a PC
src/ui_four.c           Games > Four in a row: the board, the falling disc, the opponent tabs, Undo, New game; the board's search in a task
src/reversi_core.c      Games > Reversi without LVGL: bitboard moves and flips, passes, the board's player (negamax, alpha-beta, a node budget); plain C, tested on a PC
src/ui_reversi.c        Games > Reversi: the board, the discs turning over, the opponent tabs, Undo, New game; the board's search in a task
src/mines_core.c        Games > Mines without LVGL: the deal (redealt until a logic solver clears it), opening, chording, flags, the hint; plain C, tested on a PC
src/ui_mines.c          Games > Mines: the grid, flags, the hint, the size tabs, the clock; the first tap's deal in a task
src/pairs_core.c        Games > Pairs without LVGL: the deal, turning cards over, matches, turns and scores; plain C, tested on a PC
src/ui_pairs.c          Games > Pairs: the cards (the avatars' emoji as faces), turning them over, the size tabs, one or two players
src/nono_core.c         Games > Nonogram without LVGL: random blob pictures kept once a line-by-line solver fills them, the clues, marks; plain C, tested on a PC
src/ui_nono.c           Games > Nonogram: the clues and grid, filling and crossing by tap or drag, the size tabs, the clock; each picture made in a task
src/dots_core.c         Games > Dots and Boxes without LVGL: lines as a 64-bit word, boxes, turns, Undo, the board's player (heuristics; an exact endgame search with a table of positions); plain C, tested on a PC
src/ui_dots.c           Games > Dots and Boxes: the dots, lines and boxes, the opponent tabs, the size button, Undo, New game; the board's search in a task
src/slide_core.c        Games > Sliding tiles without LVGL: the shuffle (always solvable), sliding a row or column part, the solved check; plain C, tested on a PC
src/ui_slide.c          Games > Sliding tiles: the frame and tiles (sliding animation), the size tabs, the moves and the clock
src/lights_core.c       Games > Lights Out without LVGL: the deal (random presses, so always clearable), pressing, the fewest presses (Gaussian elimination over GF(2)); plain C, tested on a PC
src/ui_lights.c         Games > Lights Out: the grid of lights, the size tabs, the hint, restart, New game, the presses and the clock
src/five_core.c         Games > Five in a row without LVGL: the rules (freestyle, 15 x 15), the board's player (every five-point window scored, kept up to date stone by stone on a padded board; a win by fours; negamax with alpha-beta among the most promising moves, fours answered past the depth); plain C, tested on a PC
src/ui_five.c           Games > Five in a row: the board drawn by hand (only the points that change redrawn), the mark-then-place taps, the opponent tabs, Undo, New game; the board's search in a task
src/mancala_core.c      Games > Mancala without LVGL: the rules (Kalah with 4 or 6 seeds or the empty capture, and Oware: sowing, another turn, captures, feeding, the end's sweep), Undo, the board's player (negamax with alpha-beta, another turn searched as the same player's; Hard deepening within a node budget); plain C, tested on a PC
src/ui_mancala.c        Games > Mancala: the board drawn by hand, the rules' dropdown, each move sown seed by seed by a drawn hand, the opponent tabs, Undo, New game; the board's search in a task
src/checkers_core.c     Games > Checkers without LVGL: the rules (English draughts: compulsory and multiple jumps, crowning, the 80-move draw), the board's player (alpha-beta, captures searched on; Hard on a node budget)
src/ui_checkers.c       Games > Checkers: the board, a piece picked and its moves dotted, each move slid hop by hop, the opponent tabs, Undo, New game; the board's search in a task on core 0
src/sea_core.c          Games > Sea battle without LVGL: fleets placed apart, shots, sinking (the water round a ship cleared), the board's three gunners (random, hunt and follow, likeliest cell)
src/ui_sea.c            Games > Sea battle: the board's waters to fire at, your fleet, the ships left, a splash for each shot, the level tabs, Shuffle, New game
src/morris_core.c       Games > Morris without LVGL: Nine Men's Morris's rules (placing, moving, flying, mills and what they may take, the 50-move draw), the board's player (alpha-beta on a node budget)
src/ui_morris.c         Games > Morris: the board drawn with its lines, each side's hand beside it, pieces sliding into place, a mill's takes ringed, the opponent tabs, Undo, New game; the board's search in a task on core 0
src/peg_core.c          Games > Peg solitaire without LVGL: the 33-hole board, the six patterns, jumps and Undo, and the solver behind Hint (depth-first, hopeless positions remembered up to symmetry, pagoda cuts)
src/ui_peg.c            Games > Peg solitaire: the board, a peg picked and hopping over the next, the pattern tabs, Hint (in a task on core 0), Undo, Restart
src/ui_games.c          Home > Games: a card per mini game, two across, in a list that scrolls; the dumps' shared parts (devctl mini)
src/ui_boot_back.c      the BOOT button as Back: finds what a finger would tap (a dialog's way out, the ‹ button)
src/sdx.c               the puzzle line format (Import puzzles, the Files preview, Send by sound): parse, pack, format; plain C, tested on a PC
src/import_parse.c      the other puzzle files imported (a puzzle per line, OpenSudoku's XML); plain C, tested on a PC
src/gen_*.c             the puzzle generator (gen_internal.h, split by what it does: gen_geometry.c boards, gen_texts.c the layouts as text, gen_solver.c the rules and search, gen_grade.c the techniques, gen_make.c generating, gen_regions.c Jigsaw regions and Killer cages, gen_lines.c the line variants' lines, gen_hints.c hints), for the variants (Classic, X-Sudoku, Hyper, Jigsaw, Killer, Mini 6x6, Kids 4x4, Anti-Knight, Anti-King, Even-Odd, Consecutive, Non-Consecutive, Disjoint Groups, Asterisk, Kropki, XV, Greater-Than, Quadruple, Arrow, Renban, German Whispers, Skyscraper, Little Killer, Thermo, Sandwich): generator, grader, solver (Fill) and hints
src/puzzles.h           puzzle access (unpack, collection lookup)
src/puzzles_data.c      generated puzzle data
src/fonts/              Montserrat 44 and 52 px digits / 36 px timer / 12 px Mathrax clues, FontAwesome person, calendar, info, trophy, lock, star, chart, lightbulb, QR code, camera, vertical-dots (menu), undo, redo, 3x3-grid (the Built-in tab), gamepad (Games), flag and bomb (Mines) icons at 24/20 px (lv_font_conv)
src/avatars.c           the players' avatars: their groups (generated); the pixels are extras/avatars.bin (7 MB)
src/avatar_store.c      the avatars from their flash partitions (the emoji mapped; their skin tones read into PSRAM), installing them from the card
src/avatar_tones.c      the avatars' skin-tone versions: each one's avatar and tone (generated: tools/gen_avatar_tones.py)
src/bsp/                display (ST7703 / JD9365), GT911 touch, ES8311 speaker, microSD, LVGL port, the BOOT button
tools/gen_puzzles.py    regenerates src/puzzles_data.c from tools/opensudoku/
tools/gen_canon.c       regenerates src/puzzles_canon.c from the built-in puzzles (make -C tests canon)
tools/gen_avatars.py    regenerates extras/avatars.bin and src/avatars.c / .h from Noto Color Emoji (Pillow with raqm)
tools/gen_avatar_tones.py regenerates extras/avatar_tones.bin and src/avatar_tones.c: the avatars in the five skin tones
tools/gen_avatar_words.py regenerates src/avatar_words.c: each avatar's Unicode name and CLDR keywords (--cldr DIR)
tools/avatars_order.txt the avatars' order (sudoku.db keeps their numbers: only add at the end)
tools/devctl.py         screenshots (PNG) and touches over the serial port
tools/ambient_sounds.py remakes extras/sounds.bin (Home > Sounds' loops, Opus) and the tiles' icons from Blanket
tools/vendor_opus.py    vendors the libopus decoder into src/opus/ (BSD-3-Clause)
tools/make_flasher_site.sh  the GitHub Pages site: web flasher + docs + code docs (Doxygen)
tools/make_docs_site.py README.md and docs/*.md as HTML pages (for the site)
docs/screenshots.txt    the script that makes docs/screenshots/*.png
tests/                  PC-side tests: make -C tests (see Tests)
tools/opensudoku/       the downloaded .opensudoku collections
```

To change the embedded puzzles, edit `COLLECTIONS` in `tools/gen_puzzles.py` and run `python3 tools/gen_puzzles.py`, then `make -C tests canon`: it works out their canonical hashes once and writes `src/puzzles_canon.c` (the PC tests fail on a stale table).

To regenerate the avatars (a newer Noto Color Emoji, or a different size), run `python3 tools/gen_avatars.py --keep tools/avatars_order.txt`: it needs Pillow with raqm, `NotoColorEmoji.ttf` and Unicode's `emoji-test.txt` (Debian: `fonts-noto-color-emoji`, `unicode-data`), and `--keep` keeps the numbers players already have (new emoji go at the end). It writes `extras/avatars.bin` (the pixels) and a small `src/avatars.c`; `AVATAR_CRC` in `src/avatars.h` changes with the pixels, so boards ignore an older set in flash and need the new `avatars.bin` installed (see [Building](building.md)). Then run `python3 tools/gen_avatar_tones.py` (the skin-tone versions for the new set: `extras/avatar_tones.bin`, its CRC in `src/avatar_tones.c`; `AVATAR_TONED` in `src/avatar_tones.h` must match the count it prints) and `python3 tools/gen_avatar_words.py --cldr DIR` too: it writes the search's words for the new order into `src/avatar_words.c`, with the names from `emoji-test.txt` and the keywords from CLDR's English annotations. The CLDR files aren't kept in the repository: download them into `DIR` first, as `annotations-en.xml` and `annotationsDerived-en.xml`, from `https://raw.githubusercontent.com/unicode-org/cldr/release-46/common/annotations/en.xml` and `.../common/annotationsDerived/en.xml` (the script's header has the `curl` lines). `AVATAR_WORD_COUNT` in `src/avatar_search_core.h` must match the count it prints.

**Start-up screen**: while the board starts, a loading bar and a line saying what it's doing ("Reading the microSD card", "Opening sudoku.db", "Building the statistics" ...), drawn by `src/ui_splash.c` on the dark scheme (the settings aren't read yet). The bar's share of each step is its time on the board (`SPLASH_BUILD` there, and the `SPLASH_*` milestones in `src/ui_internal.h`); a new screen in `apply_theme()` gets a row there too. Until 2026-11-23 it was a picture, decoded by the hardware JPEG decoder from a 150 KB copy in the firmware.
