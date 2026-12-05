# Sea battle

[← All games](README.md) · [Features](../features.md) · [Tools & system monitor](../features-system.md)

![Sea battle: Medium, a dozen shots each](../screenshots/sea.png)

You and the board each have a fleet of five ships on a 10 × 10 grid: a carrier (5 cells), a battleship (4), a cruiser and a submarine (3 each) and a destroyer (2), each across or down, placed at random and never touching, not even corner to corner. Take turns firing at a cell of the other's waters; you fire first. The big grid is the board's waters as your shots found them: a dot for a miss, an orange cell with a ✕ for a hit, a dark one for a ship sunk. When a ship sinks, the cells round it are lightened too: no ship can be there, so there's no need to fire at them. The first to sink the whole of the other fleet wins; if the board wins, its ships still afloat are shown.

On the right, **Your fleet** is your grid small, with the board's shots on it, and **Ships to sink** shows the board's five ships, each fading to orange once sunk. Each shot makes a splash, and the last shot on each grid is framed in yellow. The line over the grids says what happened ("A hit!", "You sank its cruiser!", "The board hit your submarine"): which of its ships you hit stays secret until it sinks. The board fires a moment after you.

The tabs pick how well the board aims: **Easy** (at random, though half the time it tries next to a hit), **Medium** (it hunts on a checkerboard, then follows a hit along the ship) or **Hard** (from every way its unfound ships could still lie, it fires at the likeliest cell); none of them can see your ships. Over many games Easy needs about 63 shots to sink a fleet, Medium 44, Hard 39. Before your first shot, **Shuffle** (the crossed arrows) places your fleet again; **⟳** starts a new game, with new fleets.

[← Checkers](checkers.md) · [Morris →](morris.md)
