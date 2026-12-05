# Mandelbrot

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The Mandelbrot screen saver](../screenshots/saver-mandel.png)

A never-ending zoom into the [Mandelbrot set](https://en.wikipedia.org/wiki/Mandelbrot_set), its outside in bands of 3Blue1Brown's colours (deep blue, blue, teal, green, yellow, gold, red, pink and round again, flowing slowly) and its inside black, about 12 frames a second. Each level is twice as deep as the one before, and the board works out the next level on its second core while it zooms into the one shown, so the zoom goes as fast as that work keeps up: a level every 3 seconds near the top, slowing to half a minute at level 11 and a minute by level 18, where each point takes over a thousand steps. In a 30-minute session it gets some 25 levels down, tens of millions of times deeper. An autopilot steers each level a little towards the most detailed edge near the middle, so the zoom keeps to the spirals, seahorses and small copies of the set along the edge. The first 10 levels are worked out in ordinary single-precision numbers; deeper, where those can no longer tell neighbouring points apart, the middle of the view is kept in 128-bit fixed point and its orbit worked out in that, and each point follows only its small difference from that orbit (perturbation), so the zoom can go on to level 110 (10^33 times deeper). A dive ends there, or if the autopilot finds nothing but the set's black inside, and then fades out and starts again from the whole set, somewhere else.

Choose it under **Settings → Display → Screen saver** ("Mandelbrot"). It is number 24 in `sudoku.db` (`saver_clock`), and devctl's `saver 24` shows it at once.

[← Starfield](starfield.md) · [Liquid mixing →](liquid-mixing.md)
