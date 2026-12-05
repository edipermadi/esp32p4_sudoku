# Mines

[← All games](README.md) · [Features](../features.md) · [Tools & system monitor](../features-system.md)

![Mines: Medium, a first area open and a flag placed](../screenshots/mines.png)

A grid with mines hidden in it: **Easy** 10 × 8 with 12 mines, **Medium** 13 × 10 with 24, **Hard** 16 × 12 with 40 (the tabs; changing one starts a new grid). Tap a cell to open it: its number says how many of its eight neighbours hide a mine (an empty one opens its neighbours too). Hold a cell to flag it, or take the flag off; the **flag** button swaps the two, so a tap flags. Tapping a number whose flags are all placed opens its other neighbours. The first tap is always safe and opens an area, and every grid can be cleared by logic alone, never needing a guess: the board checks each deal with a solver that works as a player would before handing it over. The **lightbulb** rings a hidden cell the open numbers prove safe (it doesn't trust your flags). Above the grid: the mines left to flag, the time (counted only while the screen is shown), and how it's going. Opening a mine shows them all and marks wrong flags. **⟳** deals a new grid. Times aren't kept.

[← Reversi](reversi.md) · [Pairs →](pairs.md)
