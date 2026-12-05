# 3D Builder

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The 3D builder screen saver](../screenshots/saver-3d-builder.png)

Grows out of a patch of noise in the middle, then crumbles away.

**Rule:** Builder 1, 2,6,9/4,6,8-9/10/M.

It runs in a 32 × 32 × 32 cube that turns slowly in space (a full turn about every 50 seconds, nodding a little up and down), 12 frames a second, each live cell a small bevelled block: deep blue at the bottom through blue, teal and green to yellow at the top, dying cells from red through pink and purple to deep blue, the far side dimmer. The cube's faces are walls (nothing wraps around). It starts again from a new random start (for the crystal and the diamond, the same single cell, the cube at a new angle) when it dies out, stands still for 20 generations or has run its time. The 3D automata run on their own engine (`saver_automata3d_core.c`).

Choose it under **Settings → Display → Screen saver** ("3D Builder"). It is number 22 in `sudoku.db` (`saver_clock`), and devctl's `saver 22` shows it at once.

[← 3D Pyroclastic](3d-pyroclastic.md)
