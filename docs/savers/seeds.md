# Seeds

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

It explodes from a small square in the middle into ever-spreading chaos.

**Rule:** B2/S: every live cell dies at once.

It runs on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second, and starts again from a new random start after 900 generations (90 seconds), or sooner if it dies out. The Life-like ones are blue with yellow newborns and dead cells fading through deep blue. Life, [Brian's Brain](brians-brain.md), [Langton's ant](langtons-ant.md) and the other 2D automata all run on one engine (`saver_automata_core.c`).

Choose it under **Settings → Display → Screen saver** ("Seeds"). It is number 15 in `sudoku.db` (`saver_clock`), and devctl's `saver 15` shows it at once.

[← Day & Night](day-and-night.md) · [Maze →](maze.md)
