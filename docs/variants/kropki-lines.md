# Kropki Lines

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Kropki Lines: variant-examples #82](../screenshots/variants/kropki-lines.png)

## The rules

[Classic](classic.md) rules, and along each **magenta line**, every two neighbours are **1 apart or one is double the other**, as if a [Kropki](kropki.md) dot (white or black) sat between each pair: 3 6 7 8 4 works (double, 1 apart, 1 apart, half). Digits may repeat on a line where the rules allow.

## On the board

- The lines run through the middle of their cells, side by side or corner to corner, and never cross.
- Two neighbours on a line that are neither 1 apart nor double or half each other turn red.
- **Puzzles → ⋮ → New puzzle → Lines → Kropki Lines**, at all four levels: 8 lines (10 from Hard on) of 3 to 6 cells.

## How to solve it

- **Few partners.** 5 has only 4 and 6 beside it, 7 only 6 and 8, 9 only 8; 1 has 2, and 2 has 1, 3 and 4. A 5, 7 or 9 on a line leaves its neighbours two digits or one.
- **No 5, 7 or 9 next to each other.** Two odd digits above 3 never share a line pair, so a line through a box often holds just one of them.
- **Chains pin themselves.** Two of 7, 8 and 9 in a row on a line force the third digit around them, much like a short [German Whispers](german-whispers.md) run.

## Worked example

**variant-examples #82**, Kropki Lines Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The lines are in the screenshot.

**Step 1: the 2 in box 2.** The 2s in r9c6 and r2c9 rule out column 6 and row 2. **r1c5 = 2**.

**Step 2: the 9 in box 2.** The 9 in r7c6 rules out the rest of column 6. **r2c5 = 9**.

**Step 3: the 5 in box 2.** The 5 in r3c7 rules out r3c6. r2c6 is next to the new 2 in r1c5 on a magenta line, and 5 is neither 1 away from 2 nor double or half of it. **r1c6 = 5**.

The line's rule mostly works like this: a digit already on a line leaves its neighbours only the few digits 1 away from it, double it or half it.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py kropki-lines: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 53 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/kropki-lines-walkthrough/step-00.png)

| [1](kropki-lines/step-01.md) | [2](kropki-lines/step-02.md) | [3](kropki-lines/step-03.md) | [4](kropki-lines/step-04.md) | [5](kropki-lines/step-05.md) | [6](kropki-lines/step-06.md) | [7](kropki-lines/step-07.md) | [8](kropki-lines/step-08.md) | [9](kropki-lines/step-09.md) | [10](kropki-lines/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](kropki-lines/step-11.md) | [12](kropki-lines/step-12.md) | [13](kropki-lines/step-13.md) | [14](kropki-lines/step-14.md) | [15](kropki-lines/step-15.md) | [16](kropki-lines/step-16.md) | [17](kropki-lines/step-17.md) | [18](kropki-lines/step-18.md) | [19](kropki-lines/step-19.md) | [20](kropki-lines/step-20.md) |
| [21](kropki-lines/step-21.md) | [22](kropki-lines/step-22.md) | [23](kropki-lines/step-23.md) | [24](kropki-lines/step-24.md) | [25](kropki-lines/step-25.md) | [26](kropki-lines/step-26.md) | [27](kropki-lines/step-27.md) | [28](kropki-lines/step-28.md) | [29](kropki-lines/step-29.md) | [30](kropki-lines/step-30.md) |
| [31](kropki-lines/step-31.md) | [32](kropki-lines/step-32.md) | [33](kropki-lines/step-33.md) | [34](kropki-lines/step-34.md) | [35](kropki-lines/step-35.md) | [36](kropki-lines/step-36.md) | [37](kropki-lines/step-37.md) | [38](kropki-lines/step-38.md) | [39](kropki-lines/step-39.md) | [40](kropki-lines/step-40.md) |
| [41](kropki-lines/step-41.md) | [42](kropki-lines/step-42.md) | [43](kropki-lines/step-43.md) | [44](kropki-lines/step-44.md) | [45](kropki-lines/step-45.md) | [46](kropki-lines/step-46.md) | [47](kropki-lines/step-47.md) | [48](kropki-lines/step-48.md) | [49](kropki-lines/step-49.md) | [50](kropki-lines/step-50.md) |
| [51](kropki-lines/step-51.md) | [52](kropki-lines/step-52.md) | [53](kropki-lines/step-53.md) |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
