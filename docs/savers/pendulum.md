# Pendulum

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The double pendulum screen saver](../screenshots/saver-pendulum.png)

Three double pendulums, in blue, yellow and red, on grey rods hanging from the middle of the screen, 25 frames a second; each lower bob draws a trail that fades out over about 4 seconds, coloured by how fast the bob went there (its colour's deep shade when slow, its palest when fast). It is the real physics (gravity, no friction; the equations of motion stepped 24 times a frame with Runge-Kutta, so the energy stays put). The three start a hair apart (a hundred-thousandth of a radian), from random high angles where the motion is chaotic: for several seconds they swing as one (only the top one shows), then they part and go three different ways. Every 2 minutes they start again from new angles.

Choose it under **Settings → Display → Screen saver** ("Pendulum"). It is number 8 in `sudoku.db` (`saver_clock`), and devctl's `saver 8` shows it at once.

[← Lissajous](lissajous.md) · [Starfield →](starfield.md)
