# Clockface

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Clockface: variant-examples #94](../screenshots/variants/clockface.png)

## The rules

[Classic](classic.md) rules, and **circles where four cells meet**. Read the four cells round the circle clockwise (top-left, top-right, bottom-right, bottom-left):

- a **white** circle's digits **increase clockwise**, starting from the smallest of the four: 1 4 6 8 around it, or 9 2 5 7 (starting at the 2);
- a **black** circle's digits **increase anticlockwise** (they decrease going clockwise): 9 7 5 2, or 3 1 8 6.

Either way the four digits all differ. Four cells without a circle can be in any order: no circle says nothing.

## On the board

- White and black circles sit on the corner the four cells share, like Kropki's dots.
- A circle whose filled cells repeat a digit, or can no longer go round its way, turns them red.
- The grader and hints know one step: each cell of a circle keeps only the digits that still go round its way, given what the other three cells can be.
- **Puzzles → ⋮ → New puzzle → Marks → Clockface**: every 2×2 block of the solution that goes round one way or the other gets its circle, about 19 of the 64.

## How to solve it

- **One step back.** Going clockwise round a white circle, the digits step up three times and down once (from the largest back to the smallest); round a black one, down three times and up once. Once a circle shows a step down (white) or up (black), the other steps must go the other way.
- **Two filled cells pin a lot.** With 1 and 7 at the top of a black circle (stepping up), the bottom-right must step down from 7 and the bottom-left must step down again: 7 > bottom-right > bottom-left > 1.
- **Four different digits.** Round a circle no digit repeats, so a digit across a corner from another rules it out too.
- **A missing circle says nothing.** About two blocks in three go round neither way, so a block without a circle can be in any order.

## Worked example

**variant-examples #94**, Clockface Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

**Step 1: r9c4.** Row 9 has 3, 2, 1, 4 and 6, column 4 has 1, 8 and 7, so by the Classic rules it could be 5 or 9. It is the bottom-right of the black circle between r8c3, r8c4, r9c3 and r9c4. Clockwise from the top-left that reads 1 7 _ 2: it already steps up once (1 to 7), so every other step must go down. A 9 would step up again from the 7. **r9c4 = 5**: 1 7 5 2, that is 1 2 5 7 anticlockwise.

**Step 2: r6c8.** The 6 of row 6 can't go in r6c2: that's the top-left of the black circle at the corner of r6c2, r6c3, r7c2 and r7c3, and r7c3 holds a 6 already. The rest of row 6 is ruled out by the Classic rules, so **r6c8 = 6**.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py clockface: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 48 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/clockface-walkthrough/step-00.png)

| [1](clockface/step-01.md) | [2](clockface/step-02.md) | [3](clockface/step-03.md) | [4](clockface/step-04.md) | [5](clockface/step-05.md) | [6](clockface/step-06.md) | [7](clockface/step-07.md) | [8](clockface/step-08.md) | [9](clockface/step-09.md) | [10](clockface/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](clockface/step-11.md) | [12](clockface/step-12.md) | [13](clockface/step-13.md) | [14](clockface/step-14.md) | [15](clockface/step-15.md) | [16](clockface/step-16.md) | [17](clockface/step-17.md) | [18](clockface/step-18.md) | [19](clockface/step-19.md) | [20](clockface/step-20.md) |
| [21](clockface/step-21.md) | [22](clockface/step-22.md) | [23](clockface/step-23.md) | [24](clockface/step-24.md) | [25](clockface/step-25.md) | [26](clockface/step-26.md) | [27](clockface/step-27.md) | [28](clockface/step-28.md) | [29](clockface/step-29.md) | [30](clockface/step-30.md) |
| [31](clockface/step-31.md) | [32](clockface/step-32.md) | [33](clockface/step-33.md) | [34](clockface/step-34.md) | [35](clockface/step-35.md) | [36](clockface/step-36.md) | [37](clockface/step-37.md) | [38](clockface/step-38.md) | [39](clockface/step-39.md) | [40](clockface/step-40.md) |
| [41](clockface/step-41.md) | [42](clockface/step-42.md) | [43](clockface/step-43.md) | [44](clockface/step-44.md) | [45](clockface/step-45.md) | [46](clockface/step-46.md) | [47](clockface/step-47.md) | [48](clockface/step-48.md) |  |  |

Solved.

<!-- /walkthrough -->
