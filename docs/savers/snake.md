# Snake

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The snake screen saver](../screenshots/saver-snake.png)

A snake on a 16 × 16 grid eating fruit and vegetables, one at a time, each an emoji (grapes, cherries, a kiwi, a carrot, broccoli, a pea pod ... 38 of them) popping up at a random empty cell; each one makes it a cell longer, until it fills the whole screen. It never traps itself: it keeps to a route that passes every cell once and comes back round (along the top, down the rest in a zigzag, back up the left edge), so its body always lies along the route with free cells ahead; while it's short it cuts across toward the fruit where that's safe, and near the end it simply goes round. It speeds up as it grows, from 7 steps a second to 33; a whole game takes about 17 minutes. Green stripes two segments wide (each segment keeps its colour as the snake moves on), the head pale with eyes looking the way it goes; full, it has nowhere left to go: it turns gold, its eyes become crosses and its mouth a wavy line, and five seconds later a new snake starts. Only the cells a step changes are redrawn.

## How it moves

Each step, the snake picks its next cell like this (`snake_step()` and `next_cell()` in `src/saver_snake_core.c`; the timing and drawing in `src/ui_saver_snake.c`):

![The snake screen saver's steps](../diagrams/snake.svg)

Choose it under **Settings → Display → Screen saver** ("Snake"). It is number 31 in `sudoku.db` (`saver_clock`), and devctl's `saver 31` shows it at once.

[← 3D maze](3d-maze.md) · [Hourglass →](hourglass.md)
