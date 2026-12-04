# Jigsaw X

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Jigsaw X: variant-examples #91](../screenshots/variants/jigsaw-x.png)

## The rules

[Jigsaw](jigsaw.md) rules, and the two long **diagonals** (tinted) also hold 1 to 9, each once, as in [X-Sudoku](x-sudoku.md). Every row, column, irregular region and diagonal has each digit once. Every puzzle has its own regions.

## On the board

- The regions are outlined with thick lines, the diagonals tinted.
- A repeat in a row, column, region or diagonal turns red; hints name the unit ("region 4", "the main diagonal").
- **Puzzles → ⋮ → New puzzle → Grids → Jigsaw X**, at all four levels.

## How to solve it

- **The diagonals cut across the regions.** A region the diagonal crosses in two cells often has the digit's last place on the diagonal, or off it.
- **The centre cell is on both diagonals.** It sees the most cells of all (up to 40), so it is often one of the first to fall.
- **Count a digit everywhere.** With five kinds of unit, a digit that's already on both diagonals and in most regions has few places left: look for hidden singles in the regions first.

## Worked example

**variant-examples #91**, Jigsaw X Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The regions are in the screenshot.

**Step 1: r1c9.** Row 1 has 3, 4, 5, 6 and 8; column 9 has 2 and 9; its region has 7. That leaves only 1. **r1c9 = 1**.

**Step 2: r2c2.** Row 2 has 1, 2, 4 and 8; column 2 has 3, 6 and 7. That leaves 5 and 9, and r2c2 is on the main diagonal, which already has a 5 in r6c6. **r2c2 = 9**.

**Step 3: r3c3.** Also on the main diagonal. Row 3 has 2, 6, 7 and 8; column 3 has 4, 5 and 9; its region has 3. **r3c3 = 1**.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py jigsaw-x: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 42 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/jigsaw-x-walkthrough/step-00.png)

| [1](jigsaw-x/step-01.md) | [2](jigsaw-x/step-02.md) | [3](jigsaw-x/step-03.md) | [4](jigsaw-x/step-04.md) | [5](jigsaw-x/step-05.md) | [6](jigsaw-x/step-06.md) | [7](jigsaw-x/step-07.md) | [8](jigsaw-x/step-08.md) | [9](jigsaw-x/step-09.md) | [10](jigsaw-x/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](jigsaw-x/step-11.md) | [12](jigsaw-x/step-12.md) | [13](jigsaw-x/step-13.md) | [14](jigsaw-x/step-14.md) | [15](jigsaw-x/step-15.md) | [16](jigsaw-x/step-16.md) | [17](jigsaw-x/step-17.md) | [18](jigsaw-x/step-18.md) | [19](jigsaw-x/step-19.md) | [20](jigsaw-x/step-20.md) |
| [21](jigsaw-x/step-21.md) | [22](jigsaw-x/step-22.md) | [23](jigsaw-x/step-23.md) | [24](jigsaw-x/step-24.md) | [25](jigsaw-x/step-25.md) | [26](jigsaw-x/step-26.md) | [27](jigsaw-x/step-27.md) | [28](jigsaw-x/step-28.md) | [29](jigsaw-x/step-29.md) | [30](jigsaw-x/step-30.md) |
| [31](jigsaw-x/step-31.md) | [32](jigsaw-x/step-32.md) | [33](jigsaw-x/step-33.md) | [34](jigsaw-x/step-34.md) | [35](jigsaw-x/step-35.md) | [36](jigsaw-x/step-36.md) | [37](jigsaw-x/step-37.md) | [38](jigsaw-x/step-38.md) | [39](jigsaw-x/step-39.md) | [40](jigsaw-x/step-40.md) |
| [41](jigsaw-x/step-41.md) | [42](jigsaw-x/step-42.md) |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
