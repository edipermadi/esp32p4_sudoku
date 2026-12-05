# Forest fire

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The forest fire screen saver](../screenshots/saver-forest.png)

A dense green forest, a ring of yellow fire spreading out from each strike, red embers behind it.

**Rule:** trees grow back quickly on bare ground, lightning strikes rarely, fire spreads to the trees next to it.

It runs on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second, and starts again from a new random start after 900 generations (90 seconds), or sooner if it dies out. The Life-like ones are blue with yellow newborns and dead cells fading through deep blue. Life, [Brian's Brain](brians-brain.md), [Langton's ant](langtons-ant.md) and the other 2D automata all run on one engine (`saver_automata_core.c`).

Choose it under **Settings → Display → Screen saver** ("Forest fire"). It is number 18 in `sudoku.db` (`saver_clock`), and devctl's `saver 18` shows it at once.

[← Star Wars](star-wars.md) · [3D Crystal growth →](3d-crystal-growth.md)
