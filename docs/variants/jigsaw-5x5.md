# Jigsaw 5×5

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Jigsaw 5×5: variant-examples #79](../screenshots/variants/jigsaw-5x5.png)

## The rules

A 5×5 grid with the digits 1 to 5: every **row**, every **column** and every **region** holds 1 to 5, each once. Five has no boxes, so the five regions are **irregular shapes** of five connected cells, outlined with thick lines, as in [Jigsaw](jigsaw.md). Every puzzle has its own regions.

## On the board

- A five-key number pad and the largest cells of any board; the regions are drawn with thick borders, as Jigsaw's.
- Hints call the regions "region 1" to "region 5".
- **Puzzles → ⋮ → New puzzle → Grids → Jigsaw 5x5**, at all four levels. Easy keeps 11 or more of the 25 cells. The regions start from the five rows and are reshaped cell by cell, then drawn again while one still has four or five cells in a row or column.

## How to solve it

- The same steps as [Jigsaw](jigsaw.md): look for **hidden singles** region by region, then in the rows and columns.
- With only five digits, **naked singles** come fast: a cell whose row, column and region show four different digits has one left.
- A region that reaches into a row or column takes its digits away from the rest of that line. On a board this small, one region usually spans three or four rows.

## Worked example

**variant-examples #79**, Jigsaw 5×5 Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

**Step 1: r3c2.** Row 3 has the 5; column 2 has 3 and 4; its region has the 1 in r5c1. Only 2 is left: **r3c2 = 2**.

**Step 2: the 1 in region 1.** Region 1 is r2c3, r2c4, r3c3, r3c4 and r4c3; four of them hold 3, 4, 5 and 2. **r3c4 = 1**.

**Step 3: the 2 in region 2.** Region 2 is r1c3, r1c4, r1c5, r2c5 and r3c5. r1c3 and r1c5 hold 1 and 4, and the 2s in r2c1 and r3c2 rule out r2c5 and r3c5 (their rows). **r1c4 = 2**.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py jigsaw-5x5: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 12 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/jigsaw-5x5-walkthrough/step-00.png)

| [1](jigsaw-5x5/step-01.md) | [2](jigsaw-5x5/step-02.md) | [3](jigsaw-5x5/step-03.md) | [4](jigsaw-5x5/step-04.md) | [5](jigsaw-5x5/step-05.md) | [6](jigsaw-5x5/step-06.md) | [7](jigsaw-5x5/step-07.md) | [8](jigsaw-5x5/step-08.md) | [9](jigsaw-5x5/step-09.md) | [10](jigsaw-5x5/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](jigsaw-5x5/step-11.md) | [12](jigsaw-5x5/step-12.md) |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
