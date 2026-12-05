# Hourglass

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The hourglass screen saver](../screenshots/saver-hourglass.png)

An hourglass of falling sand that keeps time by the minute. About 2,800 grains, each a 4-pixel square, lie in six layers of 3Blue1Brown's gold, yellow and red, every grain a slightly different shade of its layer. They run through a neck three grains wide in a dim blue glass between two wooden plates. Each step, from the bottom row up, a grain falls into the cell below if it's empty, else slides down to the left or right, else stays (a falling sand automaton, 57 steps a second, 30 frames). A cell a grain has just left stays shut until the next step, so gaps climb up through packed sand one row at a time and the stream breaks into separate grains, as in real sand. The piles stand at 45 degrees, sand's angle of repose more or less. The top bulb empties through a crater over the neck, the middle of each layer first and the sides sliding in after, so the layers bend into a V on the way down. The bulbs' walls are never shallower than 45 degrees, so no grain is left on them.

The top bulb drains in about 50 seconds. The glass then waits for the next minute on the clock and turns over just as it begins, a one-minute timer. The pile from the bottom bulb hangs from the top for a moment and falls, and its layers, already bent, mix a little more each time. Without the clock (no Wi-Fi yet) it turns over 3 seconds after draining. Only the cells a step changes are redrawn.

The automaton is in `src/saver_hourglass_core.c`, the drawing and the minute in `src/ui_saver_hourglass.c`.

Choose it under **Settings → Display → Screen saver** ("Hourglass"). It is number 32 in `sudoku.db` (`saver_clock`), and devctl's `saver 32` shows it at once.

[← Snake](snake.md) · [Galton board →](galton-board.md)
