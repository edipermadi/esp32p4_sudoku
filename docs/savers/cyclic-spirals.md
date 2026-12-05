# Cyclic spirals

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The cyclic spirals screen saver](../screenshots/saver-cyclic.png)

Random noise organises itself into big turning spirals, in a wheel of colours.

**Rule:** 8 states; a cell moves on to the next state when at least 5 of the 48 cells within 3 of it are already there.

It runs on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second, and starts again from a new random start after 900 generations (90 seconds), or sooner if it dies out. The Life-like ones are blue with yellow newborns and dead cells fading through deep blue. Life, [Brian's Brain](brians-brain.md), [Langton's ant](langtons-ant.md) and the other 2D automata all run on one engine (`saver_automata_core.c`).

Choose it under **Settings → Display → Screen saver** ("Cyclic spirals"). It is number 11 in `sudoku.db` (`saver_clock`), and devctl's `saver 11` shows it at once.

[← Langton's ant](langtons-ant.md) · [Rock paper scissors →](rock-paper-scissors.md)
