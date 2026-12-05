# Nonogram

[← All games](README.md) · [Features](../features.md) · [Tools & system monitor](../features-system.md)

![Nonogram: 10 x 10, two cells filled](../screenshots/nonogram.png)

A square grid hiding a picture. Each row's and column's numbers are its runs of filled cells, in order (a row marked `3 1` has three filled cells together, then a gap, then one). Tap a cell to fill it (tap again to empty it), or drag along a row or column to fill every cell you pass; the **✕** button switches to crossing cells out instead, to note the ones you know are empty. A line whose filled cells match its numbers has them dimmed; when every line matches, the picture is shown on its own with the time it took. The tabs pick the size: **5 x 5**, **8 x 8**, **10 x 10**, **12 x 12** or **15 x 15**; **⟳** makes a new picture. Every picture can be solved one line at a time, with no guessing, and has only one answer: the board makes random blobs (mirrored half the time) and keeps a picture only once a solver working line by line fills it all in, flipping a cell it got stuck on and trying again otherwise (in a task on core 0; a 15 x 15 one takes about 50 ms, rarely up to a second). The time counts while the screen is shown.

[← Pairs](pairs.md) · [Dots and Boxes →](dots-and-boxes.md)
