# Tools & system monitor

[← README](../README.md) · [Features](features.md) · [How to play](how-to-play.md) · [Data & storage](data.md) · [Building](building.md) · [Development](development.md) · [Remote control](devctl.md)

The tools on the home screen: Files (with the puzzle file preview and the picture and video viewer), the system monitor and the Tools page (the spectrum analyzer); the ambient sound player has a page of its own, [Sounds](features-sounds.md). The home screen itself is in [Home](features-home.md), Settings in [Settings](features-settings.md); the mini games in [Games](games/README.md).

## Tools

| **Files** | **Puzzle file preview** |
|---|---|
| ![Files](screenshots/files.png) | ![A puzzle file's preview, with Import](screenshots/file-preview.png) |

- **Files**: **Files** on the home screen lists the microSD card's folders and files (folders first, then A–Z; up to 200 per folder) with each file's size and date. Tap a folder to open it, **Up** to go back. Each row's **⋮** button opens its menu: **Rename** (an on-screen keyboard; the name must be new in that folder and can't hold `\ / : * ? " < > |`) and **Delete** (asks first). Deleting moves a file or a whole folder to the **Recycle bin** (`.trash` on the card, shown at the top of the card's root): inside it each item shows where it came from, and its **⋮** menu has **Restore** (puts it back, making its folders again if they're gone) and **Delete for good**; **Empty** clears the bin. Deleted things still take space on the card until the bin is emptied. The game's database is protected: `sudoku.db` and SQLite's files next to it (`sudoku.db-journal`, `-wal`, `-shm`) show a lock and can't be renamed or deleted, and nothing can be renamed to those names (a stray file named like the journal would be rolled back into the database). While the card is lent to a computer (**USB drive**), the screen says it can't be read. Folders are read by a worker task on core 0, so a folder of many replays doesn't hold up the screen.
- **Puzzle file preview**: in **Files**, tap an `.sdm`, `.sdx` or `.opensudoku` puzzle file (the list icon) to see what's in it: its name, how many puzzles and of which variants (and how many lines or entries aren't puzzles), and the puzzles one at a time on a board, with ‹ › to step through them and the variant and level under it. The board shows the givens, the X-Sudoku diagonals and Hyper windows tinted, Jigsaw regions as thick lines and Killer cages dashed with their sums (Even-Odd, Consecutive, Thermo, Sandwich, Kropki, XV and Greater-Than marks, Quadruple circles and Arrow, Renban and Whispers lines aren't drawn). **Close** goes back to the folder; **Import** imports that file, wherever it is, as **Settings → Data → Import puzzles** does for `puzzles/` (each puzzle checked for exactly one solution, a collection named after the file in **Puzzles → Imported**; a file imported already is skipped, by its name), and a notice says how it went. Import needs `sudoku.db` and the clock (set over Wi-Fi: each collection is dated), and is dimmed, with the reason under the board, without them. Up to 2000 puzzles (512 KB of the file) are shown.
- **Picture and video viewer**: in **Files**, tap a `.jpg` (the screenshots) or an `.mp4` (the exported replays) to see it full screen. Swipe left or right, or use the arrows at the sides, to go through the other pictures and videos in the same folder; a tap shows or hides the bars; **✕** closes it. Pictures bigger than the screen are scaled down to fit. JPEGs are decoded by the ESP32-P4's hardware JPEG decoder (baseline JPEGs; progressive ones can't be shown). Videos are H.264 Baseline in MP4, decoded in software (tinyh264): **play/pause**, a slider to jump anywhere and the time. A 720×720 replay plays at its real speed, showing about 8 of its 15 frames a second: one core decodes while the other converts the frame for the screen (only the rows that changed), but decoding alone nearly fills the time a frame lasts, so some frames are decoded but not shown; other phones' or cameras' videos (Main or High profile) say they can't be played.

## Tools page

| **Tools** | **Spectrum analyzer** (bars) | **Spectrum analyzer** (waterfall) |
|---|---|---|
| ![Tools](screenshots/tools.png) | ![Spectrum analyzer, bars](screenshots/spectrum.png) | ![Spectrum analyzer, waterfall](screenshots/spectrum-waterfall.png) |

- **Tools**: **Tools** on the home screen (its second page) lists the tools as cards, two across, as **Games** lists the games.
- **Spectrum analyzer**: what the board's two microphones hear, live, by frequency: 40 Hz on the left to half the sample rate on the right (12 kHz at the speaker's 24 kHz), on a log axis marked 50, 100, 200, 500 Hz, 1, 2, 5 and 10 kHz. Two views; **tap the graph** to switch between them:
  - **Bars**: each column's level from -100 dB (the bottom) to -20 dB under full scale (the top), coloured by height; a bar jumps up at once and falls back slowly, and a white mark above it holds the highest level for a moment before it drops too. Grid lines each 20 dB.
  - **Waterfall**: each spectrum a row of colour (black for quiet, through blue, purple, red and orange to yellow and white for loud), the newest at the top, the older ones moving down: about 11 seconds on screen.
  
  Under the graph, the loudest frequency (above 40 Hz) and its level, or "Quiet". A spectrum is made about 47 times a second (1024 samples, a Hann window, each 512 new samples; MIC1 and MIC2 averaged) by a worker on core 0 (about 1.3 ms of sums each), and only while the screen is open: leaving it lets the microphones go. **Gibberlink** listens to the same microphones, so while the analyzer is open it is paused (a notice says so) and comes back on as you leave; its setting isn't changed. Sounds and sound effects keep playing, and the analyzer hears them.

## System monitor

- **System monitor**: **System** on the home screen shows, refreshed every second, in five tabs (**System**, **Memory**, **Storage**, **Graphics**, **Tasks**; it reopens on the tab last used): uptime, CPU temperature, the load on each core and the last reset reason; internal RAM (free, lowest free, largest block), PSRAM (free, used) and DMA-capable RAM; the firmware's size in its app partition, NVS entries and the microSD card's free space; LVGL's frames drawn per second, how busy it is, draw time per frame, objects and timers; and every FreeRTOS task with its core, priority, state, CPU share (of one core) and free stack; tap **Name**, **Core**, **CPU** or **Stack free** above the list to sort by it (busiest first to begin with; tap again to reverse). Nothing on it may hold interrupts off on the display's core for long, or the whole screen blinks cyan: so no largest free PSRAM block (walking the 28 MB heap took 4 ms), the CPU load comes from the idle tasks' counters, and the full task list (1.5 ms to collect) is read only while the **Tasks** tab is open, by a small task on the other core (core 0), whose interrupts the display doesn't use. The **System** tab also shows the board's IP address (while Wi-Fi is connected), its Wi-Fi MAC address (the ESP32-C6's, read once Wi-Fi has connected) and its Ethernet MAC address (the ESP32-P4's own), and graphs of the last hour: CPU load (core 0 and core 1), temperature and the Wi-Fi signal strength (dBm, with a word for it: excellent, good, fair or weak; a gap while not connected); the **Memory** tab one of free internal RAM. A point is taken every 10 seconds from start-up, whether the page is open or not, so the graphs are there when you open it. It only reads, nothing is written.

| **System** | **Memory** |
|---|---|
| ![System tab](screenshots/sysmon.png) | ![Memory tab](screenshots/sysmon-memory.png) |
| **Storage** | **Graphics** |
| ![Storage tab](screenshots/sysmon-storage.png) | ![Graphics tab](screenshots/sysmon-graphics.png) |
| **Tasks** (sorted by CPU) | |
| ![Tasks tab](screenshots/sysmon-tasks.png) | |
