# Langton's ant

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The Langton's ant screen saver](../screenshots/saver-ant.png)

A yellow ant on the same 120 × 120 grid of dots as [Life](life.md), 600 steps a second: each step it turns right on a dark cell and left on a blue one, flips the cell and steps forward; the edges wrap around. It wanders chaotically for about 10,000 steps (some 17 seconds) and then suddenly builds a straight diagonal "highway" that runs off one edge and back in at the other. After 60,000 steps (about 100 seconds) the grid clears and it starts again.

Choose it under **Settings → Display → Screen saver** ("Langton's ant"). It is number 9 in `sudoku.db` (`saver_clock`), and devctl's `saver 9` shows it at once.

[← Brian's Brain](brians-brain.md) · [Cyclic spirals →](cyclic-spirals.md)
