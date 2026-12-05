# Rock paper scissors

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The rock paper scissors screen saver](../screenshots/saver-rps.png)

Turbulent spiral waves of three colours chasing each other.

**Rule:** 3 states; 3 of the 8 neighbours beat a cell.

It runs on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second, and starts again from a new random start after 900 generations (90 seconds), or sooner if it dies out. The Life-like ones are blue with yellow newborns and dead cells fading through deep blue. Life, [Brian's Brain](brians-brain.md), [Langton's ant](langtons-ant.md) and the other 2D automata all run on one engine (`saver_automata_core.c`).

Choose it under **Settings → Display → Screen saver** ("Rock paper scissors"). It is number 12 in `sudoku.db` (`saver_clock`), and devctl's `saver 12` shows it at once.

[← Cyclic spirals](cyclic-spirals.md) · [Excitable medium →](excitable-medium.md)
