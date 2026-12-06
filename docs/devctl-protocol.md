# devctl serial protocol

`devctl` is the board's remote control over its USB-UART port: screenshots, touches, and files on the microSD card. It's built for documentation and testing. `tools/devctl.py` is the ready-made client. This page describes the wire protocol, for writing a client of your own or for debugging one.

- Firmware: `src/devctl.c` and the `src/devctl_*.c` files it dispatches to (a file per command group; `src/devctl_internal.h`). The summary in `src/devctl.h` should match this page.
- Commands run in the LVGL task (`devctl_poll()` from `loop()`), one at a time. The UI doesn't run while a command is busy, except where the command lets it (`wait`, touches).

## Connection

| | |
|---|---|
| Port | The **UART** USB-C port (CH343 bridge, `/dev/ttyACM*` on Linux, VID:PID `1a86:55d3`). Not the USB OTG port. |
| Settings | 115200 baud at boot, 8N1, no flow control |
| Reset | Opening the port pulses DTR/RTS, and the board's auto-reset circuit **restarts it**. Expect a fresh boot every time the port is opened. Set DTR and RTS **low before opening** (in pyserial: `dtr = rts = False` on an unopened `Serial()`): if they stay asserted, as pyserial and many terminals do by default, the board is held in reset or download mode. |
| Ready | After boot the board prints the line `DEVCTL ready`. Commands sent before it are lost. Wait about 1 s more for the first screen to settle. With Wi-Fi, allow about 12 s if the clock must be set (time on Home, the daily puzzle). |

The port also carries the firmware's log (`printf`, ESP-IDF `E (...)` lines, crash dumps). These can show up between protocol lines at any time. A client must skip lines it doesn't expect, and never assume the next line is the answer.

## Framing

- **Host → board:** one command per line, ended by `\n` (`\r` is ignored). Up to 4095 characters (a longer line is cut off). Arguments are separated by single spaces. Bytes outside printable ASCII (32–126) are dropped, so line noise left by the reset is harmless. Sending a bare `\n` first is a good way to clear any half line.
- **Board → host:** lines ended by `\n`.
- **Answers:** every command ends with exactly one final line:
  - `OK <command>` once it's done (for some commands, with extra fields, see below), or
  - `ERR <reason>` if it failed or wasn't understood (`ERR unknown: <line>` for an unknown command).

  Send the next command only after the final line. The board reads its input between commands, and its receive buffer is 2 KB.
- **Numbers:** decimal, except CRC-32 values: 8 hex digits, lowercase from the board.
- **CRC-32:** the usual one (zlib / PNG / Ethernet, polynomial `0xEDB88320` reflected, init and final XOR `0xFFFFFFFF`), as Python's `zlib.crc32`.
- **Base64:** standard alphabet with `+` `/` and `=` padding.
- **Compression (`z`):** `shot`, `get`, `put` and `sql` take a `z` that compresses what they send as base64: zlib format (deflate with the zlib header and Adler-32, as Python's `zlib.compress` / `zlib.decompress`; the board uses its ROM's miniz). The data lines then carry the compressed bytes, while the sizes and CRC-32 in the `BEGIN` / `END` lines and arguments are still those of the data itself, checked after inflating. Without `z` everything is sent as it is, as before. `tools/devctl.py` always uses it: a screenshot comes about 4× smaller, `sudoku.db` about 8×; data that doesn't compress (a firmware image, photos) stays about the same.

## Commands

### Session

| Command | Answer | Notes |
|---|---|---|
| `ping` | `OK pong` | |
| `sounds` | `SOUNDS <playing\|paused>, <n> in the mix, <n> flashed; underruns <n>; decoding <ms> ms in <ms> ms up; stack left <bytes>`, then `OK sounds` | How Home → Sounds keeps up: 10 ms chunks a playing sound went short of, the time spent decoding (two readings apart give its share of core 0), and the least stack its task has had left. |
| `heap [1]` | `HEAP internal <free>, largest <block>, min ever <n>; dma <free>, largest <block>; psram <free>, largest <block>`, then `OK heap` | Free memory in bytes. With `1`, ESP-IDF's per-region summary follows (`heap_caps_print_heap_info`). Internal RAM is the scarce one: the MP4 export wants one free block of about 52 KB (else it uses PSRAM). |
| `genbench <variant\|all> [level\|all] [n]` | `GENBENCH CPU <MHz> MHz, <n> puzzles each`, then a line per variant and level: `GENBENCH <variant> <level>: avg <ms> ms, min <ms>, max <ms>; on level <k>/<n>; <clues> clues`, then `OK genbench`; or `ERR genbench: <why>` | Times the puzzle generator (nothing is saved): `n` puzzles (default 5, at most 200) of each, from fixed seeds (the same every run, so builds compare), each on the worker core like **New puzzle**. The CPU runs at full speed even while the screen is dark (power save drops it to 180 MHz) and the screen doesn't time out meanwhile. Variant and level: a number, a name or the start of one, any case (`greater`, `kids`, `exp`); `all` for every one (Kids 4×4: Easy and Medium). While it runs, a full-screen **Benchmarking** panel (the variant, level and puzzle it's on) covers the screen and takes every touch. `ERR genbench: a puzzle is being solved ...` while the game screen is open with an unsolved puzzle (leave it first); `ERR genbench: <what>: try again when it's done` while New puzzle or Learn is making one, or while something is using the microSD card: an MP4 export, a screenshot being saved, Files deleting or restoring (or scanning a folder), a firmware update, the card being set up or formatted, the USB drive (a computer has the card), or `sudoku.db`'s worker with anything to do (a save, an import, a CSV export, a backup). `all all 5` takes a few minutes: allow a long timeout (a line comes after each variant and level). |
| `baud <n>` | `OK baud <n>` | Sent at the old speed. The board then switches its port to `n` (≥ 9600). Switch the host side too, wait about 100 ms, flush the input, and `ping` to check. `tools/devctl.py` uses 921600. The speed lasts until the next reset. |

### SQL

| Command | Answer | Notes |
|---|---|---|
| `sql [z <size>] <base64>` | lines `SQL C\t<column>\t<column>...` (before each statement's rows, if it has columns) and `SQL R\t<value>\t<value>...` (a row), then `OK sql <rows> <changes>[ truncated]`; or, after the lines so far, `ERR sql: <message>`. With `z`: `SQL BEGIN z`, lines `Q <n> <base64>` (those `C` / `R` lines, without `SQL `, compressed, framed as a screenshot), `SQL END <bytes> <crc32>`, then the `OK` or `ERR` line | The base64 of the SQL (UTF-8): one or more statements, any text, `;` and newlines included; with `z <size>`, of the SQL compressed (`<size>`: its length inflated, 64 KB at most). The whole line holds 4096 characters (about 3000 bytes of base64 data); a longer line is cut off, so check the length before sending. It runs on `sudoku.db`'s own task, a statement for 20 s at most (`ERR sql: interrupted after 20 s`). Values are escaped: `\\` `\t` `\n` `\r`; NULL is `\N`; a blob `x'<hex>'`. `<rows>`: rows returned; `<changes>`: rows inserted, updated or deleted; `truncated`: more than 256 KB of result, the rest left out. A transaction left open is rolled back (`ERR sql: a transaction was left open: rolled back`). `ERR sql: no sudoku.db ...` without a card, or while it's lent over USB. Serial only. |

### Touch and screen

Coordinates are screen pixels, 0–719, from the top left. Values outside are clamped. While a command touches, the real touch panel is ignored; the panel takes over again after the release.

| Command | What it does |
|---|---|
| `tap <x> <y>` | Presses for 120 ms, then releases. |
| `tap <target>`, `long <target> [ms]` | The same on the middle of a target as `ui` lists it (anything after `tap` but two numbers: `tap 159 Sudoku` is a text), named by its path (`s.5.2.0.1`, a key `t.2.0.1.2.0#3`), its LVGL id (`lv_button52`; a button matrix's keys share theirs) or its text, case ignored. Best is the whole text or one of its ` \| ` parts, symbols left out (`Puzzles`, `List` for `[left]  List`, `New puzzle`); then a symbol's name (`close`, `[search]`); then a piece of the text (`jigsaw 5`). Answers `OK tap <path> <x> <y> "<text>"` (`OK long ...`) once tapped, or, nothing tapped, `ERR tap: ...`: nothing matches; several match equally well (the first four named with their paths: give a path); or the target is disabled. Works over Gibberlink too. |
| `long <x> <y> [ms]` | Presses for `ms` (default 1000), then releases. |
| `swipe <x1> <y1> <x2> <y2> [ms]` | Presses at the start, moves in steps of about 20 ms over `ms` (default 300), then releases at the end. |
| `press <x> <y>` | Puts a finger down (for gestures by hand). |
| `move <x> <y>` | Moves it, still pressed. |
| `release [<x> <y>]` | Lifts it, at that point (default 0 0). |
| `wait <ms>` | Lets the UI run for `ms`: animations, timers, and database results arriving. |
| `clock` | `OK clock wifi=<state> time=set <YYYY-MM-DD HH:MM:SS>` (local time) or `OK clock wifi=<state> time=unset` | Whether Wi-Fi is connected and the clock has been set (by NTP), which the daily puzzle and Trophies' Daily and Weekly tabs need. `<state>`: `off`, `starting`, `idle`, `connecting`, `connected`, `failed` or `no-radio`. The network's name, the IP and the time zone are left out. |
| `settime <ms> [<zone>]` | `OK settime <YYYY-MM-DD HH:MM:SS>` (local time, after the change) | Serial only. Sets the clock to `<ms>`, Unix time in milliseconds (as NTP would; NTP, once Wi-Fi connects, keeps it right from there), and, with `<zone>`, the time zone as **Settings → Network** does (saved and applied): an IANA name Settings offers, e.g. `Asia/Dubai`. `ERR settime: <zone> isn't one of Settings' time zones (nothing changed)`; `ERR settime: settime <Unix time, ms> [IANA time zone]` for a time before 2023-11 or a malformed one. `devctl.py synctime` sends the computer's time and zone, and sends the time alone if the board doesn't offer the zone. |
| `screen` | Where the board is: `OK screen <name>`, the name `home1` / `home2` (Home and the menu's page), `list`, `game`, `stats`, `settings`, `wifi`, `players`, `history`, `sysmon`, `files`, `sounds`, `games`, `four`, `reversi`, `mines`, `pairs`, `nonogram`, `dots`, `slide`, `lights`, `five`, `mancala`, `checkers`, `sea`, `morris`, `peg`, `tools`, `spectrum`, `notes` (Note spectrum: the Spectrum analyzer's screen by note), `gameplays`, `trophies`, `replay`, `edit` or `other`, with `+dialog` when a dialog or overlay covers the screen (`game+dialog`). Scripts check it with `expect` (devctl.py) before tapping on. |
| `state` | The game on screen: `STATE name="<name>" variant=<v> size=<9\|6\|4> solved=<0\|1> paused=<0\|1> filled=<n>/<cells> time=<s> mistakes=<n> hints=<n>` (plus ` practice=1` / ` attack=1`), then `BOARD <81 characters>` (row by row: `1`-`9` given, `a`-`i` entered, `.` empty, `#` not on the board), then `OK state`; or `ERR state: no game on screen`. Over Gibberlink the answer is one line: `OK state s<solved> <81 characters>`. |
| `mini` | The mini game on screen (Home > Games > any), as text for a script to play from: `MINI <game> <key>=<value> ...`, then `ROW <text>` for each row of its board, top first, then `TAP <x> <y> <dx> <dy>`: the screen point of the top-left cell's centre and the step to the next column and the next row (cell `r`, `c` is at `x + c*dx`, `y + r*dy`), read from the widgets as laid out now; then `OK mini`; or `ERR mini: no mini game on screen`. Only what the screen shows: no mine that isn't shown, no face-down card. `busy=1` means taps are ignored now (the board thinking, a disc falling or turning over, a deal or a picture being made): wait and ask again. `mode` is `2p`, `easy`, `medium` or `hard`. Per game: **four** `mode turn=red\|yellow result=going\|red\|yellow\|draw moves busy`, rows of 7: `.` empty, `r` `y` discs (`R` `Y` in the winning line); tap any cell of a column. **reversi** `mode you=black\|white\|both turn result black=<n> white=<n> last=<square> busy`, rows of 8: `.` empty, `b` `w` discs, `+` a legal move for the side to move. **mines** `level state=ready\|playing\|won\|lost cols rows mines left flagmode hint=<cell\|-1> time busy`, rows: `#` hidden, `0`-`8` open, `F` flag, `*` mine shown, `X` the mine opened, `!` a wrong flag (tap opens, or flags with `flagmode=1`; `long` flags otherwise). **pairs** `cols rows players turn=1\|2 moves found=<n>/<pairs> score=<a>:<b> done miss`, rows of space-separated cards: `?` face down, the face's number when up, with `*` once matched; `miss=1`: two that differ are up and the next tap turns them back. **nonogram** `size solved crossmode time busy`, then `CLUE row\|col <i> <runs ...>` (`0`: an empty line) for every row and column, then rows: `.` blank, `#` filled, `x` crossed. **dots** `mode size turn=1\|2 score=<a>:<b> moves result=going\|1\|2\|draw busy`, rows of 2 × size + 1: `+` a dot, `-` `\|` a line drawn, `.` one not drawn, `1` `2` a box's owner, `o` an open box; here `TAP` gives the top-left dot and the dots' spacing (a line's middle is half a step from its dots). **slide** `size moves inplace solved time`, rows of space-separated tiles, `0` the space. **lights** `size presses fewest lit solved hint time`, rows: `1` on, `0` off. **five** `mode turn=black\|white result moves last=<point> mark=<point\|-1> busy`, rows of 15: `.` empty, `b` `w` stones (`B` `W` in the winning line); `TAP` gives the top-left point and the points' spacing, and a stone takes two taps on its point (the first marks it). **mancala** `rule=kalah4\|kalah6\|kalah_empty\|oware mode turn=1\|2 result=going\|1\|2\|draw store=<1>:<2> moves last=<pit\|-1> again busy think=<ms\|-1>` (player 1 the bottom row; `again=1`: the last move gave its player another turn; `think`: the board's last search), two rows of 6 seed counts, player 2's on top (its pits as shown, its store at the left), player 1's below; tap a pit to sow it (`busy=1` while it is sown). **checkers** `mode turn=red\|white result=going\|red\|white\|draw moves busy must sel=<square\|-1> think=<ms\|-1>` (`must=1`: the side to move has to jump; `sel`: the square picked, 0-31 from the bottom left, 4 a row), rows of 8 from white's side down: `.` empty (and every light square), `r` `R` a red man, king, `w` `W` white's; tap a piece, then where it goes (a multiple jump: its last square). **sea** `mode=easy\|medium\|hard turn=you\|board result=going\|you\|board shots=<you>:<board> afloat=<yours>:<board's> busy`, 10 rows of the board's waters as you know them: `.` not fired at, `o` a miss, `x` a hit, `#` a ship sunk, `-` water next to a sunk ship; then 10 `OWN` rows, your grid the same way with `s` a ship of yours not hit; tap a cell of the board's waters to fire (`busy=1` while the board aims). **morris** `mode turn=white\|black result=going\|white\|black\|draw moves busy phase=place\|move\|fly hand=<white's>:<black's> take sel=<point\|-1> think=<ms\|-1>` (`take=1`: a mill was just made and a piece to take is being picked; the piece that made it is already shown; `sel`: the point picked, 0-23), 7 rows of the 7 × 7 grid the points sit on: `.` an empty point, `w` `b` a piece, `-` no point; tap an empty point to place, a piece then a point to move, a ringed piece to take. **peg** `board=<pattern> pegs moves result=going\|solved\|one\|stuck sel=<hole\|-1> hint=<from>><to>\|none\|unknown\|- busy hintms=<ms\|-1>` (holes numbered `row * 7 + column`; `one`: a single peg left, not in the centre; `hint`: what the lightbulb last said, `-` nothing shown), 7 rows: `o` a peg, `.` an empty hole, `-` no hole; tap a peg, then where it jumps to. Serial only. |
| `fill <cell> <digit> ...` | Enters digits in the game on screen as if typed: cells 0–80 row by row, digits 1–9; the numbers after `fill` are taken in pairs, any separators (`fill 12:5 13:7`, `fill (12,5),(13,7)`). All or nothing. Answers `OK fill <entered>` or `ERR fill: <why>`. Up to 81 pairs (lines up to 511 characters). |
| `type <text>` | Adds the text, spaces and all up to the end of the line, to the box of the on-screen keyboard showing (the name and search dialog, Wi-Fi's password, a file's name), as if typed: at the cursor, within the box's length limit. Answers `OK type <added> "<the box now>"`, or `ERR type: no on-screen keyboard showing ...`. With `devctl.py`, `;` ends a command and spaces at either end are trimmed. |
| `key <name>` | A key of that keyboard: `enter` (or `ok`) as its ✓ key, so the dialog's OK runs (Search, Save, Add ...); `backspace`; `clear` (the whole box); `cancel`. Answers `OK key <name>` once the UI has had 300 ms to react, or `ERR key: ...`. `tap` on the magnifier, `type very hard`, `key enter` runs a search. |
| `pz <id> <i>/<n> <part>` | A part of a puzzle sent by sound (Share → Send by sound; also over serial, for testing): `id` 2 hex digits shared by the parts, `part` up to 110 characters of the puzzle's line. Answers `OK pz <have>/<n>`, then `OK pz done` when the last is in (the puzzle is checked, kept in Puzzles → Saved → Received and offered to play), or `ERR pz: ...`. Over sound it gets no answer, so the next part isn't missed. |
| `ui` | What a finger can tap now. First `UI screen <name> <where>`: the name as `screen` gives it, `where` one of `screen`, `dialog` (only the topmost dialog is listed: what's under it can't be tapped), `lock` (the lock screen's keys) or `dark` (the screen saver or the dark screen: one target, a tap anywhere wakes it). Then a line a target, `UI <path> <id> <x1> <y1> <x2> <y2> <kind> <state> "<text>"`: its path, the layer (`s` the screen, `t` the top layer, `y` the system layer) and the child index at each step down (`s.5.2.0.1`; a key of a button matrix, such as a tab strip, New puzzle's variants or the keyboard, `...#7`), the same for the same screen in the same state; LVGL's widget id (`lv_button52`: a counter per widget class, counting up as widgets are made, so it changes when a screen or dialog is made again; `-` with `LV_USE_OBJ_ID` off); the rectangle shown on the screen, inclusive, cut to what its parents show (a row scrolled half out of its list), targets scrolled out of view left out; its kind: `button`, `key` (a button matrix's), `kbkey` (the keyboard's), `switch`, `checkbox`, `slider`, `dropdown`, `roller`, `textbox`, `arc`, `tappable` (anything else with its own tap handler: a board cell, a row) or `backdrop` (a tap beside a dialog); its state, comma-separated: `disabled`, `checked` (the tab shown, the variant chosen, a switch on), `focused` (the text box typed into), `partial`, or `-`; and its text, all it shows joined by ` \| ` (`[play]  Continue \| Calcudoku Killer Easy #79`), symbols by name in brackets (`[close]`, `[left]`, `[search]`), a text box's text or grey hint, a slider's value and range, quotes as `'`, up to 80 bytes. Then `OK ui <n>`. Serial only. |
| `home` | Back to Home's first page, as presses of the BOOT button's Back would get there: the dialog on top closed by its way out (✕, Cancel, Close, its only OK, or a tap beside it), else the screen's ‹ Back button pressed, a step at a time with 150 ms for the UI after each (games are saved as Back saves them). A dark screen stays dark and the lock screen stays up: Home goes under them. A puzzle being made is waited for (it opens, then Back leaves it). Answers `OK home <steps> home` (`home, the screen dark`, `home, under the lock screen`), or `ERR home: <why>` without a step taken while something can't be interrupted (a firmware update, avatars or Sounds being installed into the flash, formatting the card, the USB drive, an MP4 export, a screenshot being saved, Files at work, `sudoku.db` busy) or leaving would drop work that isn't kept: a time attack running, a Learn practice puzzle with entries, digits typed into Enter puzzle (an empty Enter puzzle is closed; its Check & play is waited for, as a puzzle being made); also when a screen has no way back, after 20 steps (a dialog that asks first and keeps the screen) or after 40 s. Serial only. |
| `screenoff` | Turns the screen off as its timeout does: black, with the lock screen under it if that's on. The next tap wakes it. |
| `perf [ms]` | Runs the UI for `ms` (default 5000, at most 60000) as the main loop does, timing the screen saver showing, then answers `PERF saver=<n\|none> <ms> ms: <frames> frames, <fps> fps; tick avg <us> us (calc <us>, draw <us>, flush <us>), max <us> us; refresh <k> x, avg <us> us, max <us> us; busy <pct>%`, then `OK perf`. A tick is one frame of the saver: calc is the working out, draw the painting of its picture, flush the cache flush and marking for redraw. A refresh is LVGL putting the changed areas on the panel; it runs every 16 ms (LVGL's refresh period) even with nothing to redraw, so its average is diluted: refreshes × average is its share. Busy is ticks and refreshes as a share of the time. The analog and digital clocks have no ticks (only refreshes). A saver painted in the background (the 3D maze: `saver_painter_start()`) has a timer ticking each 10 ms that only swaps finished pictures in, so its ticks aren't frames: a second line follows, `PERF painted <k> pictures, <fps> fps; painting avg <us> us`, its real frame rate and the painter's time a picture. Serial only. |
| `saver <n> [exit]` | Shows screen saver `n` now (its number in `sudoku.db`'s `saver_clock`: 0 Dark, 1 Digital clock, 2 Life ...), as the screen timeout would, without changing the one Settings chose; one already showing (or the dark screen) is swapped for it. The next tap wakes the screen. `exit` (the 3D maze, 30, and the snake, 31, only): the snake starts 4 cells short of filling the grid (a quick look at its end); the maze's first maze is walked straight to the exit, the shortest way, instead of with a hand on the wall, so the doors and space come in minutes. `ERR saver: ...` for no such number, or `exit` with another saver. |
| `bench [n]` | Redraws the whole screen shown `n` times (default 30): `BENCH <n> frames: avg <us> us, min <us> us, max <us> us (<fps> fps)`, then `OK bench`. |
| `shot` | A screenshot (below). |

Every release is followed by 150 ms of UI time before the `OK`, so the tap's effect has started. Use `wait` for anything slower, such as a screen change with an animation (about 400 ms) or a database query.

### Screenshot

`shot [z]` sends what the panel shows (its frame buffer), dialogs and notices included:

```
SHOT BEGIN 720 720[ z]
S 0 <base64>
S 1 <base64>
...
SHOT END <bytes> <crc32>
OK shot
```

- **`S` lines:** each carries up to 96 bytes (128 base64 characters), numbered from 0. Put the bytes back together in order of `n`. With `z` (`SHOT BEGIN 720 720 z`), the bytes put together are the compressed stream: inflate it first.
- **`SHOT END`:** `<bytes>` is the total byte count of the run-length data (inflated, with `z`) and `<crc32>` covers all of it. If a log line cut into an `S` line, the CRC doesn't match (or, with `z`, inflating fails): ask again.
- **Pixel format:** the bytes are run-length coded RGB565 pixels, row by row from the top left. Each run is three bytes, `[count − 1] [pixel low byte] [pixel high byte]`, for 1–256 equal pixels.
- **Decoding:** RGB565 is `RRRRRGGG GGGBBBBB` (high byte first when read as a 16-bit value). For 8-bit colour, `r8 = r5<<3 | r5>>2`, `g8 = g6<<2 | g6>>4`, `b8 = b5<<3 | b5>>2`. The runs add up to exactly 720 × 720 pixels.
- **Cost:** the size depends on the screen: flat areas code small, photos and gradients large. At 921600 baud a typical screen takes about 1 s, or 0.35 s with `z` (about a quarter of the bytes).

If the display has no frame buffer, the answer is `ERR shot: no frame buffer`, with no `OK`.

### Files on the microSD card

**Paths** start at the card's root (`puzzles/mine.sdm`; a leading `/` is ignored, and `""` or `/` is the root). A path is one word: write a space, `%`, a control byte, or any non-ASCII byte as `%XX` (hex, of the UTF-8 bytes), for example `old%20name.txt`. The board decodes any `%XX`. The command line drops non-ASCII bytes, so they must be coded. `.`, `..` and empty parts are refused (`ERR <cmd>: no '.', '..' or empty parts in a path`). Names are FAT long names and case-insensitive.

**`sudoku.db`** (and its `-journal`) is open while the board runs, so `put`, `mv` and `rm` on it answer `ERR <cmd>: sudoku.db is open (use Settings > USB drive)`. `get` works. The copy is of that moment, and may miss a save that is still being written.

#### `ls [<dir>]`

```
L d 0 replays
L f 73728 sudoku.db
OK ls
```

One line per entry, in the card's order: `L <d|f> <size> <name>`. Folders have size 0. In names the board codes spaces, `%` and control bytes as `%XX`; other bytes (UTF-8) come as they are.

#### `get <path> [z]`

```
FILE BEGIN <size>[ z]
F 0 <base64>
F 1 <base64>
...
FILE END <bytes> <crc32>
OK get
```

The same framing as a screenshot, but with `F` lines and the raw file bytes (no run-length coding); with `z`, the file compressed (`<size>`, `<bytes>` and `<crc32>` are the file's own). An empty file sends no `F` lines and ends with `FILE END 0 00000000`. If the file can't be opened: `ERR get: can't read <path> (<reason>)`.

#### `put <path> <size> <crc32> [z <zsize>]`

The board shows a toast meanwhile: "Receiving <path> from the computer (<size>)..." while the data comes (the screen is otherwise held until it's done), then "Received ..." or "Couldn't receive <path>: <why>" for a few seconds.

Uploads `<size>` bytes whose CRC-32 is `<crc32>` (hex). With `z <zsize>`, the data lines carry the file compressed (zlib format, `<zsize>` bytes): the board inflates it as it comes, and checks `<size>` and `<crc32>` on the result. `ACK` then counts compressed bytes received.

```
host:  put puzzles/mine.sdm 5000 1a2b3c4d
board: READY
host:  D <base64 of up to 96 bytes>      × 12
board: ACK 1152
host:  D <base64>                        × 12
board: ACK 2304
...
host:  D <base64>                        (the last ones)
board: OK put 5000
```

- **Data:** after `READY`, send `D <base64>` lines, each up to 96 bytes decoded (128 characters). Shorter lines are fine anywhere; a longer one is refused.
- **Pacing:** after every 12 data lines the board answers `ACK <bytes received>`. Wait for it before sending the next 12. That keeps at most about 1.6 KB in flight, inside the 2 KB receive buffer, while the card is written. No `ACK` follows the batch that completes the file: the board answers `OK put <size>` instead.
- **Safety:** the data goes to `<path>.part`. Only when all bytes are in and the CRC matches does it replace `<path>`, so a failed upload leaves the old file untouched.
- **Errors:** they answer `ERR put: <reason>`, and the `.part` file is deleted. The board then reads and drops input until 300 ms of quiet, so leftover data lines aren't taken as commands. The reasons are:
  - `timed out waiting for data` (5 s with no line)
  - `expected a data line`
  - `bad data line` (not base64, or more than the size)
  - with `z`: `bad compressed data`, `the compressed data ended early`, `data after the end`, `more data than the size said`
  - `not the size it said`
  - `write failed (card full?)`
  - `CRC mismatch`
  - `couldn't rename the .part file`
  - `can't write <path>.part (<reason>)` (no such folder, for example), which comes instead of `READY`
- **Folders:** `put` doesn't make them. Use `mkdir` first.
- **Speed:** about 50 KB/s at 921600 baud of what's on the wire; with `z`, text and databases go 2–3× faster.

#### `mv <from> <to>`, `rm <path>`, `mkdir <path>`

| Command | Answer | Notes |
|---|---|---|
| `mv <from> <to>` | `OK mv` | Renames or moves within the card. `<to>` must not exist (`ERR mv: <to> exists (rm it first)`). |
| `rm <path>` | `OK rm` | Deletes a file, or a folder that is empty. |
| `mkdir <path>` | `OK mkdir` | Makes one folder; its parent must exist. |

Failures answer `ERR <cmd>: <path>: <reason>` with the system's reason, for example `No such file or directory`.

#### `import <path>`

Imports a puzzle file already on the card (`put` it first) as Settings > Data > Import puzzles does: `.sdm` / `.txt`, `.sdx` or `.opensudoku`, a collection named after the file, each puzzle checked and graded. The board waits for it (up to 5 minutes; the screen keeps running, and shows its usual notice), then answers `IMPORT <what happened>` and `OK import <imported> <left out>` (left out: no single solution). Failures: `ERR import: <path>: <reason>` (no such file), `ERR import: <what happened>` (imported already, no puzzle with one solution, no sudoku.db, the clock not set yet), `ERR import: no answer from sudoku.db`.

### Collections (Puzzles > Built-in, Saved, Imported)

Serial only (not over sound). A collection is named by its kind and id (`colls`); names in `colls` are coded like paths: `%XX` for a space, `%` or a control byte.

| Command | Answer | Notes |
|---|---|---|
| `colls` | `COLL <kind> <id> <puzzles> <name>` lines, then `OK colls <n>` | Every collection, in the tabs' order: `builtin` (ids 1–16, fixed), `saved`, `imported` (ids: their rows in `sudoku.db`, unique within the kind; a deleted one's id can be reused). `ERR colls: no sudoku.db` without a card. |
| `open <kind> <id> <n>` | `OK open <puzzle>` | Opens puzzle `<n>` (from 1) of the collection on the game screen as a tap on the Puzzles screen does, e.g. `open builtin 5 12` answers `OK open Gnome 1 Easy #12`. `ERR open: no saved collection 3`, `ERR open: <name> has puzzles 1 to <n>`, `ERR open: a dialog or overlay is open ...` (close it first), `ERR open: a time attack is running`. Without a card, a game in progress makes a dialog ask first: `OK open <puzzle> (asking first)`. |
| `colldel <kind> <id>` | `OK colldel <name> deleted` | Deletes a `saved` or `imported` collection as the Puzzles screen's **⋮ → Delete collection** does: its puzzles stay on the board (their solves, History and Gameplays too); an imported collection's file can be imported again. The screens are brought up to date; the Puzzles screen keeps the collection it showed, or goes to the first one on its tab if that was the one deleted. `ERR colldel: no imported collection 4`, or the card's busy reason (as `genbench`). |

## A minimal client

```python
import serial, time, zlib, base64

s = serial.Serial()
s.port, s.baudrate, s.timeout = "/dev/ttyACM1", 115200, 0.5
s.dtr = s.rts = False          # set before opening: held asserted, they keep the board in reset
s.open()                       # (the open itself still restarts it)
while b"DEVCTL ready" not in s.readline():
    pass
time.sleep(1)

def cmd(line, final):
    s.write((line + "\n").encode())
    while True:
        l = s.readline().decode(errors="replace").strip()
        if l.startswith(final) or l.startswith("ERR"):
            return l

print(cmd("ping", "OK"))                       # OK pong
print(cmd("tap 513 308", "OK"))                # Home > Puzzles

data = b"hello\n"
print(cmd("put hello.txt %d %08x" % (len(data), zlib.crc32(data)), "READY"))
print(cmd("D " + base64.b64encode(data).decode(), "OK put"))
```

`tools/devctl.py` adds the speed switch, screenshot decoding to PNG (with `--blur` for private areas), downloads, paced uploads, scripts (`--script`, one command per line, `#` comments) and retries on garbled screenshots. Run `python3 tools/devctl.py -h` for its usage.
