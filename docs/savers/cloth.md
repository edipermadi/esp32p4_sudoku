# Cloth

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The cloth screen saver](../screenshots/saver-cloth.png)

A sudoku board as a sheet of cloth, 25 frames a second: a built-in puzzle's grid in 3Blue1Brown's blues (the box lines pale and thick) with its given digits in yellow, hung from the four box corners of its top edge so it drapes a little between them, and blown by a gusting wind that rises from calm, swings from side to side and sends ripples rolling over it. A light up to the left shades the folds; where the cloth turns over, its back shows darker, the digits mirrored. It is a real cloth simulation (28 × 28 particles joined by springs along the threads, across the diagonals and two apart, moved by Verlet steps; the wind pushes each bit of cloth by how squarely it faces the air going past). After 90 seconds the pins let go one by one and the cloth blows away off one side; the next puzzle's cloth fades in.

Choose it under **Settings → Display → Screen saver** ("Cloth"). It is number 29 in `sudoku.db` (`saver_clock`), and devctl's `saver 29` shows it at once.

[← Ising magnet](ising-magnet.md) · [3D maze →](3d-maze.md)
