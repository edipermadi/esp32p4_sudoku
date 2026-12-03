# Same Difference Lines

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Same Difference Lines: variant-examples #88](../screenshots/variants/same-difference-lines.png)

## The rules

[Classic](classic.md) rules, and **violet lines**: along a line, **every two neighbours are the same distance apart**, 1 or more: 2 5 8 5 2 (3 apart each time), or 6 7 6 7, or 1 9 1. Each line has its own distance, and it isn't given. The digits may go up and down; unlike [Sequence Lines](sequence-lines.md), digits may repeat on a line where the rules allow.

## On the board

- The lines run through the middle of their cells, side by side or corner to corner, and never cross.
- Filled digits on a line that no one distance can join turn red.
- **Puzzles → ⋮ → New puzzle → Lines → Same Diff.**, at all four levels: 8 lines (10 from Hard on) of 3 to 6 cells.

## How to solve it

- **Two neighbours fix the distance.** Once two cells side by side on a line are filled, every other neighbour pair is that far apart: each empty cell next to a filled one has only two digits left, often one.
- **Big distances leave few digits.** A distance of 5 or more can't have a 5 on it at all, and with 8 the line is 1 9 1 9.
- **Ends meet in the middle.** A cell between two filled cells must be the same distance from both: 2 _ 8 leaves only 5, and 2 _ 7 nothing at all.

## Worked example

**variant-examples #88**, Same Difference Lines Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The lines are in the screenshot.

**Step 1: r6c8.** Row 6 has 3, 8 and 9; box 6 has 1 and 4; column 8 has 5 and 7. That leaves 2 and 6. r6c8 starts the line r6c8, r7c8 (7), r8c9, r7c9 (9): a 2 would put 2 and 7 five apart, so r8c9 would be 2, and 2 is 7 away from the 9. **r6c8 = 6**.

**Step 2: r8c9.** Row 8 has 2, 3, 4 and 5; column 9 has 1 and 9; box 9 has 7. That leaves 6 and 8. On the same line, 6 and 7 are 1 apart, so r8c9 is 1 from the 7 and 1 from the 9. **r8c9 = 8**.

**Step 3: the 1 in row 2.** Columns 1 and 4 and box 2 rule out r2c1, r2c4 and r2c6. r2c7 ends the line r3c5 (6), r3c6 (7), r2c7: 6 and 7 are 1 apart, so r2c7 is 6 or 8. **r2c8 = 1**.

The line's rule mostly works like this: two filled neighbours give the line's distance, and from then on each cell on it has at most two digits left.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py same-difference-lines: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 50 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/same-difference-lines-walkthrough/step-00.png)

| [1](same-difference-lines/step-01.md) | [2](same-difference-lines/step-02.md) | [3](same-difference-lines/step-03.md) | [4](same-difference-lines/step-04.md) | [5](same-difference-lines/step-05.md) | [6](same-difference-lines/step-06.md) | [7](same-difference-lines/step-07.md) | [8](same-difference-lines/step-08.md) | [9](same-difference-lines/step-09.md) | [10](same-difference-lines/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](same-difference-lines/step-11.md) | [12](same-difference-lines/step-12.md) | [13](same-difference-lines/step-13.md) | [14](same-difference-lines/step-14.md) | [15](same-difference-lines/step-15.md) | [16](same-difference-lines/step-16.md) | [17](same-difference-lines/step-17.md) | [18](same-difference-lines/step-18.md) | [19](same-difference-lines/step-19.md) | [20](same-difference-lines/step-20.md) |
| [21](same-difference-lines/step-21.md) | [22](same-difference-lines/step-22.md) | [23](same-difference-lines/step-23.md) | [24](same-difference-lines/step-24.md) | [25](same-difference-lines/step-25.md) | [26](same-difference-lines/step-26.md) | [27](same-difference-lines/step-27.md) | [28](same-difference-lines/step-28.md) | [29](same-difference-lines/step-29.md) | [30](same-difference-lines/step-30.md) |
| [31](same-difference-lines/step-31.md) | [32](same-difference-lines/step-32.md) | [33](same-difference-lines/step-33.md) | [34](same-difference-lines/step-34.md) | [35](same-difference-lines/step-35.md) | [36](same-difference-lines/step-36.md) | [37](same-difference-lines/step-37.md) | [38](same-difference-lines/step-38.md) | [39](same-difference-lines/step-39.md) | [40](same-difference-lines/step-40.md) |
| [41](same-difference-lines/step-41.md) | [42](same-difference-lines/step-42.md) | [43](same-difference-lines/step-43.md) | [44](same-difference-lines/step-44.md) | [45](same-difference-lines/step-45.md) | [46](same-difference-lines/step-46.md) | [47](same-difference-lines/step-47.md) | [48](same-difference-lines/step-48.md) | [49](same-difference-lines/step-49.md) | [50](same-difference-lines/step-50.md) |

Solved.

<!-- /walkthrough -->
