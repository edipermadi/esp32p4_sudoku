# esp32p4_sudoku

[![Firmware](https://github.com/edipermadi/esp32p4_sudoku/actions/workflows/firmware.yml/badge.svg?branch=main)](https://github.com/edipermadi/esp32p4_sudoku/actions/workflows/firmware.yml)
[![Release](https://img.shields.io/github/v/release/edipermadi/esp32p4_sudoku?sort=semver)](https://github.com/edipermadi/esp32p4_sudoku/releases/latest)
[![License: MIT](https://img.shields.io/github/license/edipermadi/esp32p4_sudoku)](LICENSE)
[![Web flasher](https://img.shields.io/badge/flash-in%20browser-blue?logo=googlechrome&logoColor=white)](https://edipermadi.github.io/esp32p4_sudoku/)
![LVGL](https://img.shields.io/badge/LVGL-9.6-343839)

A touch-screen Sudoku for the **Waveshare ESP32-P4-WIFI6-Touch-LCD-4B** (4" 720×720 MIPI-DSI, GT911 touch, ES8311 speaker), built with LVGL 9.6 as an Arduino sketch.

## Online

On GitHub Pages, updated with each release:

| | Link | What's there |
|---|---|---|
| **Web flasher** | [edipermadi.github.io/esp32p4_sudoku](https://edipermadi.github.io/esp32p4_sudoku/) | Installs the latest release on the board from Chrome or Edge on a desktop computer, over the UART USB port, with no Arduino IDE needed ([details](docs/building.md#web-flasher)) |
| **Documentation** | [edipermadi.github.io/esp32p4_sudoku/docs](https://edipermadi.github.io/esp32p4_sudoku/docs/) | This README and everything in [`docs/`](docs/) as web pages: features, every variant, data, building, internals |
| **Code documentation** | [edipermadi.github.io/esp32p4_sudoku/code](https://edipermadi.github.io/esp32p4_sudoku/code/) | The firmware's code, documented with Doxygen: files, functions, structures, the screens diagram ([how it's made](docs/development.md)) |

## Screenshots

| Home | Puzzles | Game |
|---|---|---|
| ![Home](docs/screenshots/home.png) | ![Puzzles](docs/screenshots/puzzles.png) | ![Game](docs/screenshots/game.png) |
| **Statistics** | **Trophies** | **Settings** |
| ![Statistics](docs/screenshots/statistics.png) | ![Trophies](docs/screenshots/trophies.png) | ![Settings](docs/screenshots/settings-display.png) |
| **Replay** | **Share** | **Rules** |
| ![Replay](docs/screenshots/replay.png) | ![Share](docs/screenshots/share.png) | ![Rules](docs/screenshots/rules.png) |
| **New puzzle** | **History** | **System monitor** |
| ![New puzzle](docs/screenshots/new-puzzle.png) | ![History](docs/screenshots/history.png) | ![System monitor](docs/screenshots/sysmon-tasks.png) |

Captured from the board over its serial port (see [Screenshots and remote control](docs/devctl.md)). More, by topic, in [Features](docs/features.md).

## Highlights

- **1600 puzzles in flash** from the [OpenSudoku](https://opensudoku.gitlab.io/) collections, plus a generator for new ones at four levels and a daily puzzle.
- **[Variants](docs/variants/README.md)**: <!-- gen:variant-count -->95<!-- /gen:variant-count -->, in the New puzzle dialog's four tabs, each from the easiest to the hardest:<!-- gen:variant-links-readme -->
  - **Grids** (25): [Kids 4×4](docs/variants/kids-4x4.md), [Mini 6×6](docs/variants/mini-6x6.md), [Mini 8×8](docs/variants/mini-8x8.md), [Classic](docs/variants/classic.md), [Center Dot](docs/variants/center-dot.md), [Girandola](docs/variants/girandola.md), [Asterisk](docs/variants/asterisk.md), [X-Sudoku](docs/variants/x-sudoku.md), [Hyper](docs/variants/hyper.md), [Percent Sudoku](docs/variants/percent-sudoku.md), [Extra Regions](docs/variants/extra-regions.md), [Disjoint Groups](docs/variants/disjoint-groups.md), [Clone Sudoku](docs/variants/clone-sudoku.md), [Jigsaw 5×5](docs/variants/jigsaw-5x5.md), [Jigsaw 6×6](docs/variants/jigsaw-6x6.md), [Jigsaw 7×7](docs/variants/jigsaw-7x7.md), [Jigsaw 8×8](docs/variants/jigsaw-8x8.md), [Jigsaw](docs/variants/jigsaw.md), [Jigsaw X](docs/variants/jigsaw-x.md), [Toroidal Sudoku](docs/variants/toroidal-sudoku.md), [Point Symmetry](docs/variants/point-symmetry.md), [Magic Square](docs/variants/magic-square.md), [Anti-Diagonal](docs/variants/anti-diagonal.md), [159 Sudoku](docs/variants/159-sudoku.md), [Argyle](docs/variants/argyle.md)
  - **Marks** (29): [Even-Odd](docs/variants/even-odd.md), [Prime Sudoku](docs/variants/prime-sudoku.md), [High-Low](docs/variants/high-low.md), [Consecutive](docs/variants/consecutive.md), [Greater-Than](docs/variants/greater-than.md), [Fortress](docs/variants/fortress.md), [Local Min/Max](docs/variants/local-min-max.md), [Quadruple](docs/variants/quadruple.md), [Mathrax](docs/variants/mathrax.md), [XV](docs/variants/xv.md), [Kropki](docs/variants/kropki.md), [Difference Dots](docs/variants/difference-dots.md), [Product Dots](docs/variants/product-dots.md), [Ratio Dots](docs/variants/ratio-dots.md), [Anti-King](docs/variants/anti-king.md), [Anti-Knight](docs/variants/anti-knight.md), [Chess Sudoku](docs/variants/chess-sudoku.md), [Miracle](docs/variants/miracle.md), [Anti-Queen 9s](docs/variants/anti-queen-9s.md), [Search Nine](docs/variants/search-nine.md), [Dutch Flatmates](docs/variants/dutch-flatmates.md), [Quadro](docs/variants/quadro.md), [Battenburg](docs/variants/battenburg.md), [Clockface](docs/variants/clockface.md), [Count Circles](docs/variants/count-circles.md), [Diagonal Consecutive](docs/variants/diagonal-consecutive.md), [Non-Consecutive](docs/variants/non-consecutive.md), [Anti-XV](docs/variants/anti-xv.md), [Diagonal Non-Consecutive](docs/variants/diagonal-non-consecutive.md)
  - **Lines** (23): [Thermo](docs/variants/thermo.md), [Slow Thermo](docs/variants/slow-thermo.md), [Arrow](docs/variants/arrow.md), [Average Lines](docs/variants/average-lines.md), [Pill Arrows](docs/variants/pill-arrows.md), [Palindrome](docs/variants/palindrome.md), [Weak Palindrome](docs/variants/weak-palindrome.md), [Renban](docs/variants/renban.md), [Parity Lines](docs/variants/parity-lines.md), [Kropki Lines](docs/variants/kropki-lines.md), [German Whispers](docs/variants/german-whispers.md), [Dutch Whispers](docs/variants/dutch-whispers.md), [Double Arrow](docs/variants/double-arrow.md), [Region Sum Lines](docs/variants/region-sum-lines.md), [Zipper Lines](docs/variants/zipper-lines.md), [Sequence Lines](docs/variants/sequence-lines.md), [Same Difference Lines](docs/variants/same-difference-lines.md), [Nabner](docs/variants/nabner.md), [Between Lines](docs/variants/between-lines.md), [Lockout Lines](docs/variants/lockout-lines.md), [10 Lines](docs/variants/10-lines.md), [Entropic Lines](docs/variants/entropic-lines.md), [Modular Lines](docs/variants/modular-lines.md)
  - **Clues** (18): [Killer](docs/variants/killer.md), [Doublers](docs/variants/doublers.md), [Frame](docs/variants/frame.md), [Outside Sudoku](docs/variants/outside-sudoku.md), [Skyscraper](docs/variants/skyscraper.md), [Little Killer](docs/variants/little-killer.md), [Product Killer](docs/variants/product-killer.md), [Calcudoku Killer](docs/variants/calcudoku-killer.md), [Sandwich](docs/variants/sandwich.md), [Rossini](docs/variants/rossini.md), [X-Sums](docs/variants/x-sums.md), [Before Nine](docs/variants/before-nine.md), [Next to Nine](docs/variants/next-to-nine.md), [Battlefield](docs/variants/battlefield.md), [Odd/Even Skyscrapers](docs/variants/odd-even-skyscrapers.md), [Sum Skyscrapers](docs/variants/sum-skyscrapers.md), [Numbered Rooms](docs/variants/numbered-rooms.md), [Sumless Killer](docs/variants/sumless-killer.md)<!-- /gen:variant-links-readme -->
- **Helpers**: a left-handed layout, pencil marks, Auto notes, digit-first entry, cell colours, undo/redo, mistake check, step-by-step hints (up to X-Wing, Swordfish and XY-Wing, or nudges only), a Learn mode for ten techniques and every variant's own rule, a tour of the game screen, starred puzzles and a 10-minute time attack.
- **Players, statistics and trophies**: per-player progress and emoji avatars, a history calendar, charts, achievements, daily and weekly leaderboards.
- **Replays**: every solve can be played back, or exported as an H.264 MP4 video.
- **Data on the microSD card** in a SQLite database (`sudoku.db`), with CSV export, one-tap database backups, puzzle import, a file manager with a Recycle bin (the database protected), a picture/video viewer and a puzzle file preview, screenshots, USB drive mode and firmware updates from the card.
- **Wi-Fi clock**, light and dark mode, a night mode, accent colours, colour-blind friendly colours, lock screen, a choice of screen savers (a dim digital or analog clock, or animations in 3Blue1Brown's colours: Game of Life, digital rain, strange attractors, boids with hawks, Lissajous figures, double pendulums, a starfield flown through, a never-ending zoom into the Mandelbrot set, coloured liquids stirred and mixing, raindrops rippling a pool, two galaxies colliding, an Ising magnet, a sudoku board as cloth blowing in the wind, a walk through a random 3D maze, a snake eating fruit till it fills the screen, an hourglass of falling sand turned over each minute, a Galton board filling a bell curve, a music visualizer of what the microphones hear, Brian's Brain, Langton's ant and eight more cellular automata, each its own choice, and four 3D cellular automata in a turning cube, each its own choice too), synthesised sound effects, remote control by sound (Gibberlink / ggwave) and a system monitor with graphs of the last hour.

## Documentation

Also online, as web pages, with the code documentation next to them: see [Online](#online).

| Page | What's in it |
|------|--------------|
| [Features](docs/features.md) | Everything the game does, by topic: puzzles, playing, players & progress, settings & system |
| [How to play](docs/how-to-play.md) | Which button does what, as a table |
| [Variants](docs/variants/README.md) | Each of the <!-- gen:variant-count -->95<!-- /gen:variant-count --> variants on its own page: rules, tips, a worked example with a screenshot, and the whole puzzle solved step by step |
| [Data & storage](docs/data.md) | `sudoku.db` and its tables, backups, firmware update, USB drive, format, factory reset, saving |
| [Internals](docs/internals/README.md) | How the game works inside: [puzzle generator](docs/internals/generator.md), [database design](docs/internals/database.md) (tables, how they connect, upgrades) |
| [Building and releases](docs/building.md) | Arduino settings, `arduino-cli`, GitHub Actions releases, the web flasher |
| [Development](docs/development.md) | Regenerating puzzles and fonts, colours, sounds, tests, puzzle generation speed on the board, source layout |
| [Screenshots and remote control](docs/devctl.md) | `tools/devctl.py`: screenshots, simulated touches, files on the card over serial |
| [devctl protocol](docs/devctl-protocol.md) | The serial wire protocol, for other tools |

## Quick build

```
arduino-cli compile -b esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=32M,PartitionScheme=custom,ChipVariant=prev3 .
```

Needs esp32 Arduino core 3.3.x, LVGL 9.6.0 and `extras/lv_conf.h` at `~/Arduino/libraries/lv_conf.h`. The flash layout is the sketch's own `partitions.csv`, and the avatars go into their partition once (`extras/avatars.bin`); see [Building](docs/building.md) for the details.

## Credits

The puzzles come from the [OpenSudoku](https://opensudoku.gitlab.io/) collections, which include puzzles from Gnome Sudoku. The board support code is shared with the `esp32p4_86box` project. The player avatars are [Noto Color Emoji](https://github.com/googlefonts/noto-emoji) (SIL Open Font License 1.1), as images in `extras/avatars.bin` (made by `tools/gen_avatars.py`). Data over sound is [ggwave](https://github.com/ggerganov/ggwave) by Georgi Gerganov (MIT, in `src/ggwave/`); the ES7210 and ES8311 register setup follows Espressif's `esp_codec_dev` drivers (Apache-2.0). The ambient sounds (Home → Sounds) are from [Blanket](https://github.com/rafaelmardojai/blanket), by their authors on freesound.org, soundbible.com and Wikimedia Commons (CC0, CC BY, CC BY-SA, public domain; credited on the Sounds screen), as Opus in `extras/sounds.bin` (made by `tools/ambient_sounds.py`), decoded with [libopus](https://opus-codec.org/) (BSD-3-Clause, in `src/opus/`).

---

Powered by [Claude Code](https://claude.com/claude-code)
