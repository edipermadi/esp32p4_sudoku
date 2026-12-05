# Attractor

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The strange attractor screen saver](../screenshots/saver-attractor.png)

Strange attractors (Clifford and de Jong: a point moved again and again by sine and cosine formulas) drawn point by point: from black and a few scattered sparks (each new point flashes white for a moment) the shape's outline gathers, then it fills in as more points come (150 a frame at first, up to 100,000 a second), each pixel going from deep blue through blue, green and yellow to white the more often it is hit (on a log scale). After 2 minutes the screen clears and the next one is drawn from nothing. The formulas' four numbers are random, kept only when the points spread out rather than settle into a loop.

Choose it under **Settings → Display → Screen saver** ("Attractor"). It is number 5 in `sudoku.db` (`saver_clock`), and devctl's `saver 5` shows it at once.

[← Rain](rain.md) · [Boids →](boids.md)
