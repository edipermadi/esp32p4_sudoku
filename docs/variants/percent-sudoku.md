# Percent Sudoku

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Percent Sudoku: variant-examples #93](../screenshots/variants/percent-sudoku.png)

## The rules

[Classic](classic.md) rules, and the tinted cells make a **% sign**, each of whose three parts must also hold 1 to 9, each once:

- the **anti-diagonal**, from the top-right corner to the bottom-left one;
- the **top-left window**: rows 2–4, columns 2–4 (the sign's upper circle);
- the **bottom-right window**: rows 6–8, columns 6–8 (its lower circle).

The windows are two of [Hyper](hyper.md)'s four, and the diagonal is one of [X-Sudoku](x-sudoku.md)'s two.

## On the board

- The 27 cells of the sign are tinted.
- A repeat on the diagonal or in a window turns red; hints name them ("Look at the anti-diagonal", "the top-left window").
- **Puzzles → ⋮ → New puzzle → Grids → Percent**.

## How to solve it

- The diagonal and the two windows are three more "boxes": a hidden single can be in any of them.
- The diagonal crosses neither window, so a cell has at most 26 neighbours: 20, and 6 more on the diagonal or 3 more in a window.
- The diagonal passes through the corner boxes 3 and 7 and the centre box: in each of them it takes three of the nine digits, which helps in those boxes.
- The sign is the same turned half round or mirrored across either diagonal, but not a quarter turn: the windows would move off the sign.

## Worked example

**variant-examples #93**, Percent Sudoku Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

**Step 1: r1c9, on the diagonal.** Row 1 has 4, 2, 5, 7, 9 and 3, box 3 adds 1, so by the Classic rules r1c9 could be 6 or 8. The anti-diagonal has a 6 already (r7c3). **r1c9 = 8**.

**Step 2: r2c2, in the top-left window.** Row 2 has 5, 6 and 1; column 2 has 4, 6, 5, 8 and 3; box 1 has 4, 2, 5 and 6. That leaves 7 or 9, and the top-left window has a 7 (r4c4). **r2c2 = 9**.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py percent-sudoku: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 42 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/percent-sudoku-walkthrough/step-00.png)

| [1](percent-sudoku/step-01.md) | [2](percent-sudoku/step-02.md) | [3](percent-sudoku/step-03.md) | [4](percent-sudoku/step-04.md) | [5](percent-sudoku/step-05.md) | [6](percent-sudoku/step-06.md) | [7](percent-sudoku/step-07.md) | [8](percent-sudoku/step-08.md) | [9](percent-sudoku/step-09.md) | [10](percent-sudoku/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](percent-sudoku/step-11.md) | [12](percent-sudoku/step-12.md) | [13](percent-sudoku/step-13.md) | [14](percent-sudoku/step-14.md) | [15](percent-sudoku/step-15.md) | [16](percent-sudoku/step-16.md) | [17](percent-sudoku/step-17.md) | [18](percent-sudoku/step-18.md) | [19](percent-sudoku/step-19.md) | [20](percent-sudoku/step-20.md) |
| [21](percent-sudoku/step-21.md) | [22](percent-sudoku/step-22.md) | [23](percent-sudoku/step-23.md) | [24](percent-sudoku/step-24.md) | [25](percent-sudoku/step-25.md) | [26](percent-sudoku/step-26.md) | [27](percent-sudoku/step-27.md) | [28](percent-sudoku/step-28.md) | [29](percent-sudoku/step-29.md) | [30](percent-sudoku/step-30.md) |
| [31](percent-sudoku/step-31.md) | [32](percent-sudoku/step-32.md) | [33](percent-sudoku/step-33.md) | [34](percent-sudoku/step-34.md) | [35](percent-sudoku/step-35.md) | [36](percent-sudoku/step-36.md) | [37](percent-sudoku/step-37.md) | [38](percent-sudoku/step-38.md) | [39](percent-sudoku/step-39.md) | [40](percent-sudoku/step-40.md) |
| [41](percent-sudoku/step-41.md) | [42](percent-sudoku/step-42.md) |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
