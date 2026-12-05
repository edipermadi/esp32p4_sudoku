# Day & Night

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

Blobs of day and night that grow, merge and dissolve.

**Rule:** B3678/S34678.

It runs on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second, and starts again from a new random start after 900 generations (90 seconds), or sooner if it dies out. The Life-like ones are blue with yellow newborns and dead cells fading through deep blue. Life, [Brian's Brain](brians-brain.md), [Langton's ant](langtons-ant.md) and the other 2D automata all run on one engine (`saver_automata_core.c`).

Choose it under **Settings → Display → Screen saver** ("Day & Night"). It is number 14 in `sudoku.db` (`saver_clock`), and devctl's `saver 14` shows it at once.

[← Excitable medium](excitable-medium.md) · [Seeds →](seeds.md)
