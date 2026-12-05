# 3D maze

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The 3D maze screen saver](../screenshots/saver-maze3d.png)

A walk through a random maze at eye level, about 14 frames a second: corridors lined with panels in 3Blue1Brown's blues (two to a wall block, bevelled, riveted at the corners, the lower one with a glowing strip) fading into the dark ahead, a light over every cell (a glowing square in a frame on the dark ceiling, a soft halo round it and a pool of light on the floor below), though not all of them work: about 1 in 25 is dead (dark glass, no pool) and 1 in 10 more is faulty, now and then flickering off, dim and on again for a second or two, a dim floor. Every maze is new, and large: 20 × 20 to 30 × 30 cells, half the time with long winding corridors (a recursive backtracker), half with many short branches (Prim's method), and always with exactly one way between any two cells. The walk starts at a random cell; the exit is the dead end farthest from it, its end wall a pair of airlock doors in yellow panels, pulsing: the maze is a space ship. The walker keeps its right hand on the wall, which always finds the exit (often by way of dead ends), and leaves footprints on the floor, toes pointing the way it went, each way on its own side of the corridor: walking back out of a dead end you see its way in beside you, where it turned the prints bend round the corner (a foot coming in, the next one pointing the way it went on), and at a junction they show which corridors it has already been down. It steps a cell a second and turns smoothly; at the exit the doors slide apart on space, stars beyond them, and it walks out and floats there for two minutes, slowly looking round and bobbing, while a big banded planet in blue and teal, lit from one side, drifts into view (the stars are the same ones the doorway showed, so stepping out is seamless); then the picture fades out and the next maze fades in, about 18 minutes a maze on average (from a few minutes up to some 47): with **Screen saver for** at 10 or 20 minutes, a walk often ends before it gets there. Each frame is cast on the second CPU core into a second picture while the screen shows the last one, a ray for every two columns of the screen (as the first 3D games did), stepping down the panel texture where each ray hits; the walls are shaded by their distance and by which way they face, the glowing strips fogged less, and far walls drawn plain (too small to see the panels). A minimap in the top right corner fills in as the walker looks round: the walls and floor it has seen (blocks of 3 or 4 px on a darkened square), the way it has walked lit in teal, the exit in yellow once it has come into view, and the walker as a white dot with a tick the way it faces; it fades with the maze and is gone out in space.

## How the walker moves

From one maze to the next (`new_maze()`, `decide()` and `maze3d_step()` in `src/saver_maze3d_core.c`; the drawing in `src/ui_saver_maze3d.c`):

![The 3D maze walker's moves](../diagrams/maze3d.svg)

Choose it under **Settings → Display → Screen saver** ("3D maze"). It is number 30 in `sudoku.db` (`saver_clock`), and devctl's `saver 30` shows it at once.

[← Cloth](cloth.md) · [Snake →](snake.md)
