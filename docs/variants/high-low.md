# High-Low

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![High-Low: variant-examples #84](../screenshots/variants/high-low.png)

## The rules

[Classic](classic.md) rules, and some cells are marked: a **shaded** (blue) cell holds a **low** digit, 1 to 4; a cell with a **ring** holds a **high** one, 6 to 9. Unmarked cells can hold anything, and a 5 is never on a mark.

## On the board

- About a third of the cells are marked: blue for low, a grey ring for high (a given can be marked too).
- A digit of the wrong kind turns red at once.
- **Puzzles → ⋮ → New puzzle → Marks → High-Low**, at all four levels.

## How to solve it

- A mark leaves a cell four digits at most. Whenever the Classic rules leave a cell two or three digits, its mark often picks one.
- **The 5 goes unmarked.** Each row, column and box has one 5, always in an unmarked cell: in a box with few unmarked cells, the 5 has few places.
- Count by kind in a unit: four low digits, four high ones and the 5. Once a row shows its four low digits, every other cell in it is 5 or high.

## Worked example

**variant-examples #84**, High-Low Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The marks are in the screenshot.

**Step 1: the 1 in box 1.** The 1s in r9c3 and r2c9 rule out column 3 and row 2. r3c1 and r3c2 are ringed: high, so not 1. **r1c1 = 1**.

**Step 2: the 3 in box 1.** Row 1, row 3, column 2 and column 3 each have a 3 already. **r2c1 = 3**.

**Step 3: the 5 in box 1.** Rows 1 and 3 and column 2 each have a 5, which leaves only r2c3. **r2c3 = 5**.

The marks do most of their work like step 1: in a box, a ringed cell drops out of the search for 1, 2, 3 and 4, a shaded one out of the search for 6 to 9 (and both for 5).

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py high-low: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 47 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/high-low-walkthrough/step-00.png)

| [1](high-low/step-01.md) | [2](high-low/step-02.md) | [3](high-low/step-03.md) | [4](high-low/step-04.md) | [5](high-low/step-05.md) | [6](high-low/step-06.md) | [7](high-low/step-07.md) | [8](high-low/step-08.md) | [9](high-low/step-09.md) | [10](high-low/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](high-low/step-11.md) | [12](high-low/step-12.md) | [13](high-low/step-13.md) | [14](high-low/step-14.md) | [15](high-low/step-15.md) | [16](high-low/step-16.md) | [17](high-low/step-17.md) | [18](high-low/step-18.md) | [19](high-low/step-19.md) | [20](high-low/step-20.md) |
| [21](high-low/step-21.md) | [22](high-low/step-22.md) | [23](high-low/step-23.md) | [24](high-low/step-24.md) | [25](high-low/step-25.md) | [26](high-low/step-26.md) | [27](high-low/step-27.md) | [28](high-low/step-28.md) | [29](high-low/step-29.md) | [30](high-low/step-30.md) |
| [31](high-low/step-31.md) | [32](high-low/step-32.md) | [33](high-low/step-33.md) | [34](high-low/step-34.md) | [35](high-low/step-35.md) | [36](high-low/step-36.md) | [37](high-low/step-37.md) | [38](high-low/step-38.md) | [39](high-low/step-39.md) | [40](high-low/step-40.md) |
| [41](high-low/step-41.md) | [42](high-low/step-42.md) | [43](high-low/step-43.md) | [44](high-low/step-44.md) | [45](high-low/step-45.md) | [46](high-low/step-46.md) | [47](high-low/step-47.md) |  |  |  |

Solved.

<!-- /walkthrough -->
