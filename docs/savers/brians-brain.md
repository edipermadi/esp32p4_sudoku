# Brian's Brain

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The Brian's Brain screen saver](../screenshots/saver-brain.png)

A cellular automaton on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second. A cell is off, firing or dying: an off cell fires when exactly two of its eight neighbours fire, a firing cell is dying a generation later and off the one after; the edges wrap around. It never settles: little spaceships stream out every way, collide and make more. Firing cells are yellow, dying ones blue, then they fade out through deep blue. If the activity dies down to almost nothing, or after 5000 generations, it starts again from a random soup.

Choose it under **Settings → Display → Screen saver** ("Brian's Brain"). It is number 10 in `sudoku.db` (`saver_clock`), and devctl's `saver 10` shows it at once.

[← Life](life.md) · [Langton's ant →](langtons-ant.md)
