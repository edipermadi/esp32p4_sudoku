# Peg solitaire

[← All games](README.md) · [Features](../features.md) · [Tools & system monitor](../features-system.md)

![Peg solitaire: the full board, a few jumps in, a hint shown](../screenshots/peg.png)

A cross-shaped board of 33 holes. A peg jumps over a peg next to it, across or down (not on a slant), into the empty hole just beyond, and the peg jumped over comes off. Tap a peg (the holes it can jump to get a dot), then a dot: it hops over, and the other peg goes. The aim: one peg left, in the centre hole.

The tabs pick the starting pattern, from small to large: **Cross** (6 pegs), **Plus** (9), **Fireplace** (11), **Pyramid** (16), **Arrow** (17) and **Full** (32, every hole but the centre). Every one of them can finish in the centre.

The lightbulb looks for a way to finish from where the pegs are now. If there's one, it rings the peg to jump in yellow and puts a yellow dot where it lands (tap the dot to make that jump). If there's none, it says so: undo a jump or two and ask again. Following the hints from any start always gets to the end. On the Full board, though, after a few jumps of your own the search sometimes can't tell in time (there are millions of ways the jumps can go): then it says so, rather than guess. **↺** takes back the last jump, as far back as the start; **⟳** sets the pattern up again. The line over the board counts the pegs left and the jumps made, and at the end says how it finished: in the centre, elsewhere, or with jumps run out.

[← Morris](morris.md)
