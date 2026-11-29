# Toroidal Sudoku

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Toroidal Sudoku: variant-examples #85](../screenshots/variants/toroidal-sudoku.png)

## The rules

The rules are [Jigsaw](jigsaw.md)'s: every **row**, every **column** and every one of the nine irregular **regions** holds 1 to 9, each once. The difference is that the board **wraps around**, like the surface of a donut: the right edge joins the left edge and the bottom joins the top. A region can run off one edge and carry on at the other side, so on the screen it may look like two or three separate pieces.

## On the board

- The frame is drawn **pale** where a region crosses the edge and **dark** where a region ends there. A pale stretch on the right of a row means the cells at both ends of that row belong to the same region. The corners are always dark.
- Hints call the regions "region 1" to "region 9".
- **Puzzles → ⋮ → New puzzle → Grids → Toroidal**, at all four levels. Each puzzle has its own regions. The generator moves the 3×3 boxes by one or two cells, so some of them already wrap, and then trades cells across region borders, including across the edges, while keeping every region in one piece on the torus. It draws a new map until at least three regions cross an edge and no region has eight or nine cells in one row or column.

## How to solve it

- Solve it like [Jigsaw](jigsaw.md): look for **hidden singles** region by region, then in the rows and columns.
- Before you start, **trace the regions that wrap**. The pieces of a region at the left and right edges (or the top and bottom) hold 1 to 9 between them, so a digit in one piece rules that digit out of the other.
- The usual Jigsaw counting still works: nine rows hold each digit nine times, and so do nine regions, so the cells where a group of regions sticks out of a group of rows hold the same digits as the cells where the rows stick out of the regions.

## Worked example

**variant-examples #85**, Toroidal Sudoku Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

Region 1 wraps around all four corners. Its cells are r1c1-r1c3, r2c3 and r1c9 at the top, plus r9c1-r9c3 and r9c9 along the bottom. On the torus, those nine cells form one piece. Its givens are the 3 in r1c2 and the 2 in r1c3.

**Step 1: the 6 in region 1.** r1c1 and r9c1 are ruled out by the 6 in column 1 (r8c1), r1c9 and r9c9 by the 6 in column 9 (r7c9), r2c3 by the 6 in row 2 (r2c4), and r9c2 by the 6 in column 2 (r5c2). Only r9c3 is left: **r9c3 = 6**.

**Step 2: the 8 in region 1.** The 8 in r2c1 rules out r1c1 (its column) and r2c3 (its row), and the 8 in r9c4 rules out the whole bottom part of the region. **r1c9 = 8**, the top-right corner.

**Step 3: the 5 in region 1.** The 5s in r2c5 and r9c8 leave one cell: **r1c1 = 5**. A region that wraps is still one region: the corners count together.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py toroidal-sudoku: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 44 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/toroidal-sudoku-walkthrough/step-00.png)

| [1](toroidal-sudoku/step-01.md) | [2](toroidal-sudoku/step-02.md) | [3](toroidal-sudoku/step-03.md) | [4](toroidal-sudoku/step-04.md) | [5](toroidal-sudoku/step-05.md) | [6](toroidal-sudoku/step-06.md) | [7](toroidal-sudoku/step-07.md) | [8](toroidal-sudoku/step-08.md) | [9](toroidal-sudoku/step-09.md) | [10](toroidal-sudoku/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](toroidal-sudoku/step-11.md) | [12](toroidal-sudoku/step-12.md) | [13](toroidal-sudoku/step-13.md) | [14](toroidal-sudoku/step-14.md) | [15](toroidal-sudoku/step-15.md) | [16](toroidal-sudoku/step-16.md) | [17](toroidal-sudoku/step-17.md) | [18](toroidal-sudoku/step-18.md) | [19](toroidal-sudoku/step-19.md) | [20](toroidal-sudoku/step-20.md) |
| [21](toroidal-sudoku/step-21.md) | [22](toroidal-sudoku/step-22.md) | [23](toroidal-sudoku/step-23.md) | [24](toroidal-sudoku/step-24.md) | [25](toroidal-sudoku/step-25.md) | [26](toroidal-sudoku/step-26.md) | [27](toroidal-sudoku/step-27.md) | [28](toroidal-sudoku/step-28.md) | [29](toroidal-sudoku/step-29.md) | [30](toroidal-sudoku/step-30.md) |
| [31](toroidal-sudoku/step-31.md) | [32](toroidal-sudoku/step-32.md) | [33](toroidal-sudoku/step-33.md) | [34](toroidal-sudoku/step-34.md) | [35](toroidal-sudoku/step-35.md) | [36](toroidal-sudoku/step-36.md) | [37](toroidal-sudoku/step-37.md) | [38](toroidal-sudoku/step-38.md) | [39](toroidal-sudoku/step-39.md) | [40](toroidal-sudoku/step-40.md) |
| [41](toroidal-sudoku/step-41.md) | [42](toroidal-sudoku/step-42.md) | [43](toroidal-sudoku/step-43.md) | [44](toroidal-sudoku/step-44.md) |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
