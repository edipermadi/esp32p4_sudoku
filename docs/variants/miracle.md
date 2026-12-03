# Miracle

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Miracle: variant-examples #87](../screenshots/variants/miracle.png)

## The rules

[Classic](classic.md) rules, and three rules at once: **no digit repeats a knight's move apart** (as in [Anti-Knight](anti-knight.md)), **none in cells that touch**, corners included (as in [Anti-King](anti-king.md); together these two are [Chess Sudoku](chess-sudoku.md)), and **two side-by-side cells never hold digits 1 apart** (as in [Non-Consecutive](non-consecutive.md)). The rules are so tight that a handful of given digits fix the whole grid.

## On the board

- Nothing extra is drawn: the rules are everywhere.
- Two of the same digit a knight's move apart or touching, and two side-by-side digits 1 apart, turn red.
- The hints count the moves as more cells a digit sees ("row, column, box, a knight's move away or a touching cell"), and name the neighbours when the 1-apart rule leaves a cell one digit.
- **Puzzles → ⋮ → New puzzle → Marks → Miracle**, at all four levels. Expert keeps only about 4 givens, Medium and Hard about 7, Easy about 14.

## How to solve it

- **A digit rules out a lot.** Around each digit, 8 knight's-move cells and 4 corner cells can't hold it, and the 4 side-by-side cells can't hold the digits 1 above or below it.
- **Neighbours of a placed pair.** Two digits side by side in a box leave the cells beside them few choices: next to a 5, no 4 or 6; next to a 9, no 8.
- **The same digit moves in steps.** In a box, a digit can't touch its copy in the next box over nor be a knight's move from it, so its places in a band of three boxes are almost fixed once two of them are known.

## Worked example

**variant-examples #87**, Miracle Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

**Step 1: r5c2.** Column 2 has 1, 3, 8 and 9; box 4 has 5 and 7; the 2 in r7c3 is a knight's move away (two rows down, one column right). That leaves 4 and 6, and the 3 right above in r4c2 rules out 4, 1 apart from it. **r5c2 = 6**.

**Step 2: r5c8.** Column 8 has 1, 8 and 9; box 6 has 2 and 4; row 5 has the new 6; the 7 in r3c7 is a knight's move away. That leaves 3 and 5, and the 6 right below in r6c8 rules out 5. **r5c8 = 3**.

**Step 3: r6c3.** Row 6 has 2, 5, 6 and 9; column 3 has 7; box 4 has 3; the 1 in r8c2 is a knight's move away. That leaves 4 and 8, and the 9 beside it in r6c2 rules out 8. **r6c3 = 4**.

The 1-apart rule does most of the work: once the knight's and king's moves have left a cell two digits, a neighbour usually rules one of them out.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py miracle: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 67 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/miracle-walkthrough/step-00.png)

| [1](miracle/step-01.md) | [2](miracle/step-02.md) | [3](miracle/step-03.md) | [4](miracle/step-04.md) | [5](miracle/step-05.md) | [6](miracle/step-06.md) | [7](miracle/step-07.md) | [8](miracle/step-08.md) | [9](miracle/step-09.md) | [10](miracle/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](miracle/step-11.md) | [12](miracle/step-12.md) | [13](miracle/step-13.md) | [14](miracle/step-14.md) | [15](miracle/step-15.md) | [16](miracle/step-16.md) | [17](miracle/step-17.md) | [18](miracle/step-18.md) | [19](miracle/step-19.md) | [20](miracle/step-20.md) |
| [21](miracle/step-21.md) | [22](miracle/step-22.md) | [23](miracle/step-23.md) | [24](miracle/step-24.md) | [25](miracle/step-25.md) | [26](miracle/step-26.md) | [27](miracle/step-27.md) | [28](miracle/step-28.md) | [29](miracle/step-29.md) | [30](miracle/step-30.md) |
| [31](miracle/step-31.md) | [32](miracle/step-32.md) | [33](miracle/step-33.md) | [34](miracle/step-34.md) | [35](miracle/step-35.md) | [36](miracle/step-36.md) | [37](miracle/step-37.md) | [38](miracle/step-38.md) | [39](miracle/step-39.md) | [40](miracle/step-40.md) |
| [41](miracle/step-41.md) | [42](miracle/step-42.md) | [43](miracle/step-43.md) | [44](miracle/step-44.md) | [45](miracle/step-45.md) | [46](miracle/step-46.md) | [47](miracle/step-47.md) | [48](miracle/step-48.md) | [49](miracle/step-49.md) | [50](miracle/step-50.md) |
| [51](miracle/step-51.md) | [52](miracle/step-52.md) | [53](miracle/step-53.md) | [54](miracle/step-54.md) | [55](miracle/step-55.md) | [56](miracle/step-56.md) | [57](miracle/step-57.md) | [58](miracle/step-58.md) | [59](miracle/step-59.md) | [60](miracle/step-60.md) |
| [61](miracle/step-61.md) | [62](miracle/step-62.md) | [63](miracle/step-63.md) | [64](miracle/step-64.md) | [65](miracle/step-65.md) | [66](miracle/step-66.md) | [67](miracle/step-67.md) |  |  |  |

Solved.

<!-- /walkthrough -->
