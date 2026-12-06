# Galton board

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The Galton board screen saver](../screenshots/saver-galton.png)

A [Galton board](https://en.wikipedia.org/wiki/Galton_board) (a bean machine), showing the central limit theorem. Balls in 3Blue1Brown's colours, shaded and lit from the top left, drop from a funnel five a second onto 12 rows of grey pegs, each row offset half a gap from the last, and land in 13 bins. Each ball falls under gravity. The first peg it hits in a row sends it left or right at random, a coin toss: on a real board, tiny differences in where a ball strikes decide. It bounces up a little and hops to land on top of a peg in the next row. The bin it ends in counts how many times it went right out of 12, a binomial draw, so the bins fill into a bell curve. The dim yellow curve drawn over them is where they should end: the normal curve with the binomial's spread, for 260 balls. Each run comes out a little different; over many runs the spread matches the binomial's (variance 3 bins², as the tests check).

In its bin, a ball is steered to the next free place on the stack (rows of three and two, packed) as it falls. A run drops 260 balls, or fewer if a bin gets close to full, which takes about 52 seconds. The full bins are held for 8 seconds, then the floor opens, the balls fall out, and a new run starts: about a minute each. The board and the settled balls are kept in a picture of their own, so each frame only the moving balls are redrawn.

(Balls bounced off round pegs by plain physics behave worse than a real board. Depending on the bounce settings, they either zigzagged down the middle or skipped pegs sideways, giving anywhere from no spread to three times the binomial's, and small changes swung it a lot. Hence the coin toss at each row.)

The board is in `src/saver_galton_core.c`, the drawing in `src/ui_saver_galton.c`.

Choose it under **Settings → Display → Screen saver** ("Galton board"). It is number 33 in `sudoku.db` (`saver_clock`), and devctl's `saver 33` shows it at once.

[← Hourglass](hourglass.md) · [Music visualizer →](music-visualizer.md)
