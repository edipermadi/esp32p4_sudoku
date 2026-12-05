# 3D Diamond growth

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The 3D diamond growth screen saver](../screenshots/saver-3d-diamond.png)

One cell sends out a shell that grows into a cut diamond against the walls and burns away through its 5 dying states.

**Rule:** 5-6/1-3/7/VN.

It runs in a 32 × 32 × 32 cube that turns slowly in space (a full turn about every 50 seconds, nodding a little up and down), 12 frames a second, each live cell a small bevelled block: deep blue at the bottom through blue, teal and green to yellow at the top, dying cells from red through pink and purple to deep blue, the far side dimmer. The cube's faces are walls (nothing wraps around). It starts again from a new random start (for the crystal and the diamond, the same single cell, the cube at a new angle) when it dies out, stands still for 20 generations or has run its time. The 3D automata run on their own engine (`saver_automata3d_core.c`).

Choose it under **Settings → Display → Screen saver** ("3D Diamond growth"). It is number 20 in `sudoku.db` (`saver_clock`), and devctl's `saver 20` shows it at once.

[← 3D Crystal growth](3d-crystal-growth.md) · [3D Pyroclastic →](3d-pyroclastic.md)
