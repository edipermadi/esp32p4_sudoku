# Liquid mixing

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The liquid mixing screen saver](../screenshots/saver-fluid.png)

A tank of three liquids, in 3Blue1Brown's blue, yellow and red, starting in three slanted bands, stirred by three invisible spoons that wander round on slow looping paths and pour more of their own colour as they go, about 11 frames a second. The colours fold into each other in swirls, curls and marbling; where they mix the colours blend (blue and yellow make a light green), and fresh pours cut through in pure colour. It is a real fluid simulation (Jos Stam's "stable fluids" on a 96 × 96 grid, the board's second core stepping it): the water can't be squeezed, so a spoon pushing one way sends eddies curling off behind it. Mixing can't be undone, so after 100 seconds, before it has all turned one colour, the tank fades out and a fresh one, with new bands and new paths, fades in.

Choose it under **Settings → Display → Screen saver** ("Liquid mixing"). It is number 25 in `sudoku.db` (`saver_clock`), and devctl's `saver 25` shows it at once.

[← Mandelbrot](mandelbrot.md) · [Water ripples →](water-ripples.md)
