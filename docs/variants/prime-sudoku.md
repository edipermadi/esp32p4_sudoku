# Prime Sudoku

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Prime Sudoku: variant-examples #80](../screenshots/variants/prime-sudoku.png)

## The rules

[Classic](classic.md) rules, and some cells are marked: a **shaded** (green) cell holds a **prime**: 2, 3, 5 or 7. A cell with a **ring** holds a digit that **isn't** a prime: 1, 4, 6, 8 or 9. Unmarked cells can hold either.

## On the board

- About a third of the cells are marked: green for a prime, a grey ring for not a prime (a given can be marked too).
- A digit of the wrong kind turns red at once.
- **Puzzles → ⋮ → New puzzle → Marks → Prime**, at all four levels.

## How to solve it

- A shaded cell has at most four candidates and a ringed one five. Whenever the Classic rules leave a cell two or three digits, check its mark: it often leaves one.
- Count by kind in a unit: each row, column and box holds four primes and five other digits. Once a row has all its primes, its empty cells are 1, 4, 6, 8 or 9, marked or not.
- For hidden singles, a prime can't go in a ringed cell and 1, 4, 6, 8 or 9 can't go in a shaded one. Those cells drop out of the search.

## Worked example

**variant-examples #80**, Prime Sudoku Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The marks are in the screenshot.

**Step 1: r1c3, a shaded (prime) cell.** Row 1 has 1, 5 and 9; column 3 has 3; box 1 has 7. That leaves 2, 4, 6 and 8, and the cell is a prime. **r1c3 = 2**.

**Step 2: r1c9, a ringed cell.** Row 1 now has 1, 2, 5 and 9; column 9 has 6 and 7; box 3 has 4. That leaves 3 and 8, and the cell isn't a prime. **r1c9 = 8**.

**Step 3: r2c3, a shaded (prime) cell.** Row 2 has 9, 2, 4 and 1; column 3 has 3; box 1 has 7. That leaves 5, 6 and 8, and the cell is a prime. **r2c3 = 5**.

The pattern is the same each time: the Classic rules narrow a cell to a few digits, and its mark picks one.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py prime-sudoku: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 51 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/prime-sudoku-walkthrough/step-00.png)

| [1](prime-sudoku/step-01.md) | [2](prime-sudoku/step-02.md) | [3](prime-sudoku/step-03.md) | [4](prime-sudoku/step-04.md) | [5](prime-sudoku/step-05.md) | [6](prime-sudoku/step-06.md) | [7](prime-sudoku/step-07.md) | [8](prime-sudoku/step-08.md) | [9](prime-sudoku/step-09.md) | [10](prime-sudoku/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](prime-sudoku/step-11.md) | [12](prime-sudoku/step-12.md) | [13](prime-sudoku/step-13.md) | [14](prime-sudoku/step-14.md) | [15](prime-sudoku/step-15.md) | [16](prime-sudoku/step-16.md) | [17](prime-sudoku/step-17.md) | [18](prime-sudoku/step-18.md) | [19](prime-sudoku/step-19.md) | [20](prime-sudoku/step-20.md) |
| [21](prime-sudoku/step-21.md) | [22](prime-sudoku/step-22.md) | [23](prime-sudoku/step-23.md) | [24](prime-sudoku/step-24.md) | [25](prime-sudoku/step-25.md) | [26](prime-sudoku/step-26.md) | [27](prime-sudoku/step-27.md) | [28](prime-sudoku/step-28.md) | [29](prime-sudoku/step-29.md) | [30](prime-sudoku/step-30.md) |
| [31](prime-sudoku/step-31.md) | [32](prime-sudoku/step-32.md) | [33](prime-sudoku/step-33.md) | [34](prime-sudoku/step-34.md) | [35](prime-sudoku/step-35.md) | [36](prime-sudoku/step-36.md) | [37](prime-sudoku/step-37.md) | [38](prime-sudoku/step-38.md) | [39](prime-sudoku/step-39.md) | [40](prime-sudoku/step-40.md) |
| [41](prime-sudoku/step-41.md) | [42](prime-sudoku/step-42.md) | [43](prime-sudoku/step-43.md) | [44](prime-sudoku/step-44.md) | [45](prime-sudoku/step-45.md) | [46](prime-sudoku/step-46.md) | [47](prime-sudoku/step-47.md) | [48](prime-sudoku/step-48.md) | [49](prime-sudoku/step-49.md) | [50](prime-sudoku/step-50.md) |
| [51](prime-sudoku/step-51.md) |  |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
