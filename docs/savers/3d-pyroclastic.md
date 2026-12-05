# 3D Pyroclastic

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The 3D pyroclastic screen saver](../screenshots/saver-3d-pyro.png)

A boiling mass, for 75 seconds.

**Rule:** 4-7/6-8/10/M: the 26 neighbours around, 8 dying states.

It runs in a 32 × 32 × 32 cube that turns slowly in space (a full turn about every 50 seconds, nodding a little up and down), 12 frames a second, each live cell a small bevelled block: deep blue at the bottom through blue, teal and green to yellow at the top, dying cells from red through pink and purple to deep blue, the far side dimmer. The cube's faces are walls (nothing wraps around). It starts again from a new random start (for the crystal and the diamond, the same single cell, the cube at a new angle) when it dies out, stands still for 20 generations or has run its time. The 3D automata run on their own engine (`saver_automata3d_core.c`).

Choose it under **Settings → Display → Screen saver** ("3D Pyroclastic"). It is number 21 in `sudoku.db` (`saver_clock`), and devctl's `saver 21` shows it at once.

[← 3D Diamond growth](3d-diamond-growth.md) · [3D Builder →](3d-builder.md)
