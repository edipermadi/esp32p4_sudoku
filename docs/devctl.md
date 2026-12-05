# Screenshots and remote control

[← README](../README.md) · [Features](features.md) · [How to play](how-to-play.md) · [Data & storage](data.md) · [Building](building.md) · [Development](development.md) · [Remote control](devctl.md)

The firmware takes commands on the USB-UART port (`src/devctl.c`): it can send a screenshot of exactly what the screen shows (the panel's frame buffer, dialogs and notices included) and play touches as if a finger did them (taps, long presses, swipes). `tools/devctl.py` drives it from a computer and saves the screenshots as PNG files (it needs `pip install pyserial`):

```
python3 tools/devctl.py --port /dev/ttyACM0 shot home.png
python3 tools/devctl.py --port /dev/ttyACM0 "tap 513 308; wait 400; shot puzzles.png"
python3 tools/devctl.py --port /dev/ttyACM0 --script docs/screenshots.txt
```

- Commands: `tap X Y`, `long X Y [MS]`, `tap TARGET`, `long TARGET [MS]` (the middle of a target as `ui` lists it, by its path, its LVGL id or its text: `tap Puzzles`, `tap close`, `tap 'New puzzle'`, `tap t.2.0.1.2.0#3`; several equal matches or a disabled one: an error naming them, nothing tapped), `swipe X1 Y1 X2 Y2 [MS]`, `press X Y` / `move X Y` / `release`, `wait MS`, `ui [--raw]` (what can be tapped now: each button, key, switch ... a finger can reach on the screen or the dialog on top, with its path, LVGL's widget id, its rectangle, the point to `tap`, its kind, state and text, as a table; `--raw` gives the board's lines; see [the protocol](devctl-protocol.md)), `home` (back to Home's first page as presses of the BOOT button's Back would get there, closing dialogs and leaving screens; a dark screen stays dark, a lock screen stays up; refuses, touching nothing, while something can't be interrupted, such as a firmware update, an avatars install or an MP4 export, or leaving would drop work (a time attack, a Learn practice with entries, digits typed into Enter puzzle): see [the protocol](devctl-protocol.md)), `screenoff` (as the screen timeout: black, with the lock screen under it if that's on; the next tap wakes it), `perf [MS]` (lets the board run MS, 5000 by default, as usual while it times the screen saver showing: frames per second; each frame's working out (calc), painting (draw) and cache flush (flush); LVGL's screen refreshes, which put the picture on the panel; and how busy that keeps the board; for a saver painted in the background (the 3D maze), a second line with the pictures actually shown, its real frame rate, and the time to paint each. `saver 23; wait 2000; perf` measures the Starfield. Serial only), `saver N` (shows screen saver N now, by its number in `sudoku.db`'s `saver_clock`: 0 Dark, 2 Life, 23 Starfield ... (see [the settings table](internals/db/settings.md)), without changing the one Settings chose, so there's nothing to set back; one already showing is swapped for it, so one run can capture several; `saver 30 exit`: the 3D maze walks its first maze straight to the exit, the shortest way, for a look at the doors and space: about 3 minutes instead of 16, up to some 10), `shot FILE.png [--blur X1,Y1,X2,Y2 ...]`, `heap [1]` (free internal, DMA and PSRAM memory), `bench [N]` (redraws the whole screen shown N times, default 30, and prints the time per frame: for comparing rendering settings), `genbench VARIANT|all [LEVEL|all] [N]` (times the puzzle generator: N puzzles, default 5, of each variant and level from fixed seeds, with the CPU at full speed even if the screen is dark; prints average, min and max ms, how many came out at the level asked for and the clues; a **Benchmarking** panel blocks the screen meanwhile, and it refuses while a puzzle is being solved (the game screen open), being generated, or while the microSD card is in use (an MP4 export, a screenshot, Files, a firmware update, formatting, the USB drive, a `sudoku.db` save, import, export or backup); e.g. `genbench greater expert 10`, `genbench all`), `fill CELL:DIGIT ...`, `state` and `mini` (below), `screen` (where the board is: `home1`, `home2`, `list`, `game`, `stats`, `sysmon` ..., with `+dialog` when a dialog is open), `expect NAME ...` (a script stops unless the board is on one of those screens: put one after each step that changes screen, so a tap or swipe that didn't land never sends the taps after it somewhere else), `clock` (Wi-Fi's state and whether the time is set, e.g. `wifi=connected time=set 2026-11-21 17:43:05`: the daily puzzle and Trophies' Daily and Weekly tabs need it), `waitclock [S]` (a script waits until the time is set, default 60 s, or stops), `synctime` (sets the board's clock to this computer's, and its time zone too, as **Settings → Network** does, when Settings offers that zone; no Wi-Fi needed, so the daily puzzle, saving and importing work at once; NTP takes over once Wi-Fi connects), `ping`. Coordinates are screen pixels (0–719) from the top left. Several commands on the command line are separated by `;`; a script has one per line (`#` starts a comment).
- Opening the port restarts the board (its auto-reset circuit, which the USB serial driver pulses on every open; it can't be avoided from the computer), so the tool waits for the `DEVCTL ready` line it prints at start-up and every run starts on a fresh Home screen, which keeps screenshot scripts repeatable. `--no-wait` skips the wait.
- **A session: no restart each run.** `--serve` keeps the port open in the background (the board restarts once, when it starts); every later run for that port, from any terminal, goes through it instead of opening the port, so the board stays as the last run left it, and runs print as usual. `--stop` ends it (closing the port restarts the board), and `make upload` ends it before flashing (the flasher needs the port). If the board restarts meanwhile (**RESET**, a crash), the next run finds it again. `--sqlite` needs the port itself, so it doesn't work during a session; `--sql` does.

  ```
  python3 tools/devctl.py --port /dev/ttyACM1 --serve &
  python3 tools/devctl.py --port /dev/ttyACM1 "saver 23; wait 8000; shot stars.png; saver 19; wait 8000; shot crystal.png"
  python3 tools/devctl.py --port /dev/ttyACM1 --sql "SELECT key, value FROM settings"
  python3 tools/devctl.py --port /dev/ttyACM1 --stop
  ```

- The tool then switches the port to `--baud` (921600 by default) for the transfer; a screenshot takes well under a second. It is sent run-length coded (720 × 720 RGB565, runs of up to 256 equal pixels), then compressed (zlib), as numbered base64 lines with a CRC, so log lines from the firmware can't spoil it; a garbled one is asked for again.
- `docs/screenshots.txt` makes the pictures in the [README](../README.md) and in these docs (51 of them, about 3 minutes; `tour.png` is taken by hand): it only looks at screens (opens Easy #1 without playing it, opens New puzzle and Learn and cancels them, changes nothing) and writes `docs/screenshots/*.png`. It expects one recorded solve, for Gameplays and the replay (the Home menu always has its two pages); the board's other state (players, solves, the date) shows in the pictures as it is.
- The protocol, for other tools: send a command line, wait for `OK <command>` (or `ERR ...`). `shot` answers `SHOT BEGIN 720 720`, lines `S <n> <base64>`, `SHOT END <bytes> <crc32 hex>`, then `OK shot`.

The wire protocol (lines, answers, the screenshot and file formats, a minimal client) is in [devctl-protocol.md](devctl-protocol.md).

## Files on the microSD card over serial

The same port and tool reach the card's files, without taking the card out or using the USB drive (the game keeps running):

```
python3 tools/devctl.py --port /dev/ttyACM1 ls                       # the card's root
python3 tools/devctl.py --port /dev/ttyACM1 "ls puzzles"
python3 tools/devctl.py --port /dev/ttyACM1 "get sudoku.db backup.db"   # a backup
python3 tools/devctl.py --port /dev/ttyACM1 "mkdir puzzles; put mine.sdm puzzles/mine.sdm"
python3 tools/devctl.py --port /dev/ttyACM1 "put build/esp32p4_sudoku.ino.bin update.bin"   # then Settings > Data > Firmware update
python3 tools/devctl.py --port /dev/ttyACM1 "mv 'old name.txt' new.txt; rm new.txt"
```

- `ls [DIR]`, `get REMOTE [LOCAL]` (LOCAL defaults to the file's name), `put LOCAL [REMOTE]` (REMOTE defaults to LOCAL's name in the root; the board shows a toast while it receives the file, then whether it worked), `mv FROM TO` (TO must not exist), `rm PATH` (a file or an empty folder), `mkdir PATH`. Paths start at the card's root; quote the ones with spaces. No `.` or `..` parts.
- Transfers are compressed (zlib, both ways) and run at about 50 KB/s of compressed data: text and `sudoku.db` go 2–8× faster than that (a 160 KB `sudoku.db` in half a second), while a firmware image, which hardly compresses, still takes about a minute. The screen doesn't respond while one runs. Each is checked with a CRC-32: a download that arrives garbled is not saved, and an upload is written to `REMOTE.part`, which only replaces `REMOTE` once its CRC matches (a broken upload leaves the old file as it was).
- `sudoku.db` is open while the board runs, so it can be downloaded but not replaced, renamed or deleted over serial (to restore a backup, use **Settings → Data → USB drive**, which closes it first). A download is a copy of the moment: taken while a game is being saved, it may miss that save.
- `fill` enters a batch of digits in the game on screen, as if typed on the pad: `fill 1:9 4:2 13:6` or `fill (1,9), (4,2), (13,6)` (any separators: the numbers after `fill` go in pairs). Cells are 0–80, row by row (0 is the top left, 8 the top right, 9 the start of the second row); digits 1–9 (1–6 on Mini). Each one is an ordinary move (undo, the replay, sounds, mistakes), and the last one finishes the puzzle if it's solved, so a whole puzzle takes one command (`OK fill 45`: how many were entered). It's all or nothing: with no game on screen, a solved or paused one, a given, a cell off the board or a digit out of range, nothing is entered and the answer says why (`ERR fill: cell 1 is a given`). A cell that already holds its digit is skipped (a second tap would clear it). A line holds up to 81 pairs.
- `state` reads the game on screen as text, so a script needn't read the screenshot:

  ```
  STATE name="Easy #15" variant=Classic size=9 solved=0 paused=0 filled=38/81 time=2 mistakes=0 hints=0
  BOARD i147b83......3917.37...6..4..9..2.31.4.....9.83.6..2..7..5...19.9526......39.754.
  ```

  `BOARD` is 81 characters, row by row, numbered as for `fill`: `1`–`9` a given, `a`–`i` a digit entered (`a` = 1 ... `i` = 9), `.` empty, `#` a cell not on the board (Mini 6×6 uses 36 of the 81, Kids 4×4 16). `STATE` adds `practice=1` (Learn) or `attack=1` (Time attack) for those games. With no game on screen: `ERR state: no game on screen`.
- `mini` reads the mini game on screen (Home > Games > any) as text, for a script to play it without screenshots: a `MINI` line (the game and its state), a `ROW` line for each row of its board, and `TAP X Y DX DY`, the top-left cell's centre on the screen and the step to the next column and row, so cell `r`, `c` is tapped at `X + c*DX`, `Y + r*DY`. Lights Out, for example:

  ```
  MINI lights size=5 presses=0 fewest=13 lit=14 solved=0 hint=-1 time=0
  ROW 01101
  ROW 11111
  ROW 00001
  ROW 11000
  ROW 11001
  TAP 151 229 104 104
  ```

  It shows only what the screen does (no hidden mines, no face-down cards); `busy=1` means taps are ignored for now (the board thinking, a disc falling, a deal being made). Each game's letters are in [the protocol](devctl-protocol.md). With no mini game on screen: `ERR mini: no mini game on screen`.

## Collections

```
python3 tools/devctl.py --port /dev/ttyACM1 "import mine.sdm"                   # -> Puzzles > Imported > mine
python3 tools/devctl.py --port /dev/ttyACM1 "import variants.sdx 'puzzles/Hard ones.sdx'"
python3 tools/devctl.py --port /dev/ttyACM1 colls                              # the ids
python3 tools/devctl.py --port /dev/ttyACM1 "open builtin 5 12"                   # Gnome 1 Easy #12 -> the game screen
python3 tools/devctl.py --port /dev/ttyACM1 "open imported 1 40"
python3 tools/devctl.py --port /dev/ttyACM1 "colldel imported 1"
```

- `import LOCAL [REMOTE]` brings a puzzle file from the computer into **Puzzles → Imported** in one go: it puts the file on the card (`puzzles/` and its own name, unless REMOTE says where), then imports it exactly as **Settings → Data → Import puzzles** (or Files' Import) does: `.sdm` / `.txt`, `.sdx` (any variant) or `.opensudoku`, each puzzle checked for one solution and graded, the collection named after the file (more than 100 puzzles: "name 2", "name 3" ...). It waits for the import (grading takes a while: up to 5 minutes) and prints what happened, as the board's notice says it. The file stays on the card, like a file imported from the screen; a file imported already is refused (`colldel` it first, or give it another name), and so is any import until the board's clock is set (each collection is dated: `synctime`, or `waitclock` for Wi-Fi, first in a script that has just opened the port).
- `colls` lists every collection on the Puzzles screen's tabs, in their order: **Built-in** (`builtin`), **Saved** (`saved`, made on the board with Save) and **Imported** (`imported`), each with its **id**, its number of puzzles and its name. The other commands name a collection by its kind and id, so names with spaces need no quoting. A built-in collection's id is its place on the tab (1–16, fixed); a saved or imported one's is its row in `sudoku.db`, kept until the collection is deleted (a deleted one's id can be given to the next one made or imported).
- `open KIND ID N` opens puzzle N of a collection on the game screen, exactly as tapping it on the Puzzles screen does: the game in progress stays saved, an unfinished game of that puzzle is resumed, and **List** goes back to the collection. It's refused while a dialog or overlay is open (the lock screen among them; close it first) or a time attack runs. Without a card, a game in progress makes a dialog ask first, as on the screen, and the answer says "(asking first)". `tools/variant_shots.py` uses it to bring up each variant's example.
- `colldel KIND ID` deletes a saved or imported collection (waiting up to 30 s while `sudoku.db` is busy, as it is for a moment after start-up or `synctime`), exactly as **⋮ → Delete collection** on that screen does: its puzzles stay on the board, with their solves, History and Gameplays, so nothing played is lost; an imported collection's file can be imported again (Settings > Data > Import puzzles). The Puzzles screen and the rest are brought up to date.

## SQL on sudoku.db

```
python3 tools/devctl.py --port /dev/ttyACM1 --sql "SELECT id, name FROM players"
python3 tools/devctl.py --port /dev/ttyACM1 --mode csv --sql "SELECT * FROM solves" > solves.csv
python3 tools/devctl.py --port /dev/ttyACM1 --sqlite
```

- `--sql "..."` runs one or more statements (`;` between them) on the board's `sudoku.db` and prints each result (repeat `--sql` for more; the exit code is 1 if one failed). `--sqlite` opens a console like `sqlite3`'s: a statement ends with `;` and may span lines, the arrow keys bring back earlier ones (kept in `~/.devctl_sqlite_history`), and `.tables`, `.schema [NAME]`, `.indexes [TABLE]`, `.mode box|list|csv|tabs`, `.help` and `.quit` (or Ctrl-D) work. `--mode` picks the output: `box` (default; cells cut at 60 characters), `list` (`|` between values), `csv`, `tabs`. NULL shows as `NULL` in a box and empty in the others; a blob as `x'<hex>'`.
- The board runs it on the database's own task (the one that does all of `sudoku.db`'s work), so it never collides with a save. A statement gets 20 seconds, then it's interrupted; a result returns up to 256 KB (`LIMIT` the rest); the SQL itself can be about 3000 bytes. The screen doesn't respond while a statement runs.
- Writes work (`UPDATE`, `DELETE`, `CREATE TEMP TABLE` ...), but the screens keep their own copies of the statistics and settings, so a change shows after a restart (or, for statistics, a player switch). A transaction left open (`BEGIN` without `COMMIT`) is rolled back at the end, so the game's own saves can't get stuck behind it. Back up first (**Settings → Data → Back up database**, or `get sudoku.db`).
- SQL is serial only: it doesn't work over sound.

- The touch commands, `wait`, `fill`, `state`, `pz`, `ping`, `heap`, `screenoff` and `saver` also work as sound, with no cable: see Gibberlink in [Home, settings & system](features-settings.md) (**Settings → Sound → Gibberlink**).
- On the board, the commands are lines on the serial port (`src/devctl.h` has the protocol): a download comes as base64 lines like a screenshot; an upload sends base64 lines with an `ACK` from the board after every 12, so its 2 KB receive buffer never overflows.
