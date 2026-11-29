# Local Min/Max

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Local Min/Max: variant-examples #86](../screenshots/variants/local-min-max.png)

## The rules

[Classic](classic.md) rules, plus marked cells:

- A **grey cell is a maximum**. Its digit is **bigger than every cell side by side with it** (left, right, above and below).
- A **blue cell is a minimum**. Its digit is **smaller than every cell side by side with it**.

Cells that only touch at a corner don't count. An unmarked cell can still happen to be a maximum or a minimum; the marks only say which cells certainly are.

## On the board

- Maxima are shaded grey (as Fortress's cells) and minima blue. Every side of a marked cell has a Greater-Than sign whose point faces the smaller digit, so you can read the rule off the board.
- A digit that breaks a sign turns red together with its neighbour.
- The grader and hints narrow cells by the signs: "The maxima and minima (bigger or smaller than each neighbour) around row 5, column 6 leave it only 7".
- **Puzzles → ⋮ → New puzzle → Marks → Min/Max**, at all four levels. The generator finds every maximum and minimum in a random solution and marks about 60 % of them (45 % at Hard and Expert), so a board has around 17 to 23 marks.

## How to solve it

- **A maximum is never 1 and its neighbours are never 9; a minimum is never 9 and its neighbours are never 1.** Rule those out first.
- **Count the neighbours:** a maximum with neighbours on both sides in its row beats two different digits, so it's at least 3. A maximum in the middle of the board, with four neighbours, is at least 3 and often much more.
- **Chain the signs:** a cell between a maximum and a minimum is smaller than the one and bigger than the other, which pins it into a narrow range.
- **9s are maxima or far from them; 1s are minima or far from them.** A 9 can never sit next to a maximum, and a 1 never next to a minimum.

## Worked example

**variant-examples #86**, Local Min/Max Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

The marks are in the screenshot. The one that matters first is r3c3: a grey maximum next to the given 6 in r3c2.

**Step 1: the 1 in box 1.** The 1s in r6c2 and r9c3 rule out columns 2 and 3 at the top, the 1 in r2c9 rules out row 2, and the 1 in r3c4 rules out r3c3. **r1c1 = 1**.

**Step 2: the 5 in box 1.** The 5s in r1c4 and r4c1 rule out row 1 and r2c1. r3c3 is a maximum, so it's bigger than the 6 beside it: it can't be 5. Only r2c3 is left: **r2c3 = 5**. This is the maximum doing its work: it takes a box's low digits out of the cell.

**Step 3: the 3 in box 1.** The 3s in r1c7 and r3c5 leave **r2c1 = 3**. Keep r3c3 in mind: as a maximum next to a 6, it can only be 7, 8 or 9.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py local-min-max: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 52 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/local-min-max-walkthrough/step-00.png)

| [1](local-min-max/step-01.md) | [2](local-min-max/step-02.md) | [3](local-min-max/step-03.md) | [4](local-min-max/step-04.md) | [5](local-min-max/step-05.md) | [6](local-min-max/step-06.md) | [7](local-min-max/step-07.md) | [8](local-min-max/step-08.md) | [9](local-min-max/step-09.md) | [10](local-min-max/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](local-min-max/step-11.md) | [12](local-min-max/step-12.md) | [13](local-min-max/step-13.md) | [14](local-min-max/step-14.md) | [15](local-min-max/step-15.md) | [16](local-min-max/step-16.md) | [17](local-min-max/step-17.md) | [18](local-min-max/step-18.md) | [19](local-min-max/step-19.md) | [20](local-min-max/step-20.md) |
| [21](local-min-max/step-21.md) | [22](local-min-max/step-22.md) | [23](local-min-max/step-23.md) | [24](local-min-max/step-24.md) | [25](local-min-max/step-25.md) | [26](local-min-max/step-26.md) | [27](local-min-max/step-27.md) | [28](local-min-max/step-28.md) | [29](local-min-max/step-29.md) | [30](local-min-max/step-30.md) |
| [31](local-min-max/step-31.md) | [32](local-min-max/step-32.md) | [33](local-min-max/step-33.md) | [34](local-min-max/step-34.md) | [35](local-min-max/step-35.md) | [36](local-min-max/step-36.md) | [37](local-min-max/step-37.md) | [38](local-min-max/step-38.md) | [39](local-min-max/step-39.md) | [40](local-min-max/step-40.md) |
| [41](local-min-max/step-41.md) | [42](local-min-max/step-42.md) | [43](local-min-max/step-43.md) | [44](local-min-max/step-44.md) | [45](local-min-max/step-45.md) | [46](local-min-max/step-46.md) | [47](local-min-max/step-47.md) | [48](local-min-max/step-48.md) | [49](local-min-max/step-49.md) | [50](local-min-max/step-50.md) |
| [51](local-min-max/step-51.md) | [52](local-min-max/step-52.md) |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
