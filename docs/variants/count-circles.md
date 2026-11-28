# Count Circles

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Count Circles: variant-examples #81](../screenshots/variants/count-circles.png)

## The rules

[Classic](classic.md) rules, and some cells have a **blue circle**. A digit in a circle says **how many circles hold that digit**: a 3 in a circle means exactly three circles hold a 3, a 1 that no other circle does. Digits that aren't in any circle aren't counted: they follow only the Classic rules.

## On the board

- The circles are blue rings inside their cells, larger than an odd or not-a-prime ring.
- A digit in more circles than it says turns red; once every circle is filled, so does one in fewer.
- The grader and hints know four steps: a digit whose circles are all there leaves the other circles; one with too few circles left that could hold it (or no room beside the digits already in circles) is in none; one with exactly enough left is in all of them.
- **Puzzles → ⋮ → New puzzle → Marks → Circles**: a few digits are picked, d circles for each digit d, usually 11 to 17 circles (fewer from Hard on).

## How to solve it

- **Add up the circles.** The digits in circles add up to how many circles there are: 16 circles might be 2 + 3 + 4 + 7, or 1 + 6 + 9.
- **Big digits need room.** A 7 in a circle needs seven circles, in seven different rows, columns and boxes. Few circles left that could hold it rule it out of every circle.
- **Full counts close.** Once three circles hold a 3, no other circle is a 3. Once a digit is in a circle and only just enough circles can still take it, it's in all of them.

## Worked example

**variant-examples #81**, Count Circles Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The circles are in the screenshot: 16 of them, and the solution fills them with two 2s, three 3s, four 4s and seven 7s.

**Step 1: the 4 in box 2.** The 4s in r6c4 and r7c5 rule out r1c4 and r1c5 (their columns), and the 4 in r2c8 the rest of row 2. **r3c6 = 4**.

**Step 2: the 5 in box 3.** The 5s in r5c9 and r8c8 rule out r1c9 and r3c8. That leaves r2c7 and r3c7, and r2c7 is circled: a 5 there would need five circles holding a 5, and besides r2c7 only three circles outside its row, column and box can still be one. **r3c7 = 5**.

**Step 3: the 8 in box 3.** The 8 in r7c8 rules out r3c8. r2c7 is circled again: an 8 there would need eight circles with an 8, and only one other can still take one. **r1c9 = 8**.

The circles' rule mostly works this way: a big digit in a circle needs many circles that can still hold it, and few can.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py count-circles: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 49 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/count-circles-walkthrough/step-00.png)

| [1](count-circles/step-01.md) | [2](count-circles/step-02.md) | [3](count-circles/step-03.md) | [4](count-circles/step-04.md) | [5](count-circles/step-05.md) | [6](count-circles/step-06.md) | [7](count-circles/step-07.md) | [8](count-circles/step-08.md) | [9](count-circles/step-09.md) | [10](count-circles/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](count-circles/step-11.md) | [12](count-circles/step-12.md) | [13](count-circles/step-13.md) | [14](count-circles/step-14.md) | [15](count-circles/step-15.md) | [16](count-circles/step-16.md) | [17](count-circles/step-17.md) | [18](count-circles/step-18.md) | [19](count-circles/step-19.md) | [20](count-circles/step-20.md) |
| [21](count-circles/step-21.md) | [22](count-circles/step-22.md) | [23](count-circles/step-23.md) | [24](count-circles/step-24.md) | [25](count-circles/step-25.md) | [26](count-circles/step-26.md) | [27](count-circles/step-27.md) | [28](count-circles/step-28.md) | [29](count-circles/step-29.md) | [30](count-circles/step-30.md) |
| [31](count-circles/step-31.md) | [32](count-circles/step-32.md) | [33](count-circles/step-33.md) | [34](count-circles/step-34.md) | [35](count-circles/step-35.md) | [36](count-circles/step-36.md) | [37](count-circles/step-37.md) | [38](count-circles/step-38.md) | [39](count-circles/step-39.md) | [40](count-circles/step-40.md) |
| [41](count-circles/step-41.md) | [42](count-circles/step-42.md) | [43](count-circles/step-43.md) | [44](count-circles/step-44.md) | [45](count-circles/step-45.md) | [46](count-circles/step-46.md) | [47](count-circles/step-47.md) | [48](count-circles/step-48.md) | [49](count-circles/step-49.md) |  |

Solved.

<!-- /walkthrough -->
