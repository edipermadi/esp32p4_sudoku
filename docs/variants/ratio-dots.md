# Ratio Dots

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Ratio Dots: variant-examples #92](../screenshots/variants/ratio-dots.png)

## The rules

[Classic](classic.md) rules, and a **black dot with a number N** on the line between two side-by-side cells means one digit is **N times the other**: a 2 sits between 3 and 6 (or 1 and 2, 2 and 4, 4 and 8), a 7 only between 1 and 7. **Not every such pair has its dot**: two neighbours without one can be anything (as in [Product Dots](product-dots.md); unlike [Kropki](kropki.md), whose black dots are the 2s and are all shown).

## On the board

- A dot is a black circle with its ratio in white.
- Two neighbours whose digits don't make their dot's ratio turn red.
- **Puzzles → ⋮ → New puzzle → Marks → Ratio Dots**, at all four levels. Easy puzzles show about 70 % of the pairs that could have a dot; the harder the level, the fewer (about a quarter at Expert).

## How to solve it

- **Big ratios name their pair.** 5, 6, 7, 8 and 9 can only be 1 and that digit, and 4 is 1-4 or 2-8; a dot of 3 is 1-3, 2-6 or 3-9.
- **A 1 is nearby.** Every dot of 5 or more has a 1 on one side: two such dots on one cell make it the 1.
- **A known neighbour fixes the other.** Next to a 3, a dot of 2 leaves only 6 (1.5 isn't a digit); next to a 6, it leaves 3.

## Worked example

**variant-examples #92**, Ratio Dots Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The dots are in the screenshot.

**Step 1: r4c4.** Row 4 has 1, 3 and 9; column 4 has 4 and 7; box 5 has 2 and 5. That leaves 6 and 8. A dot with 2 joins it to the 4 in r5c4: 4 x 2 = 8, and 6 is no multiple of 4. **r4c4 = 8**.

**Step 2: r4c7.** A dot with 7 joins it to the 1 in r4c6: 7 x 1 = 7. **r4c7 = 7**.

**Step 3: r4c9.** A dot with 2 joins it to the 1 in r3c9 above: 1 x 2 = 2. **r4c9 = 2**.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py ratio-dots: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 61 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/ratio-dots-walkthrough/step-00.png)

| [1](ratio-dots/step-01.md) | [2](ratio-dots/step-02.md) | [3](ratio-dots/step-03.md) | [4](ratio-dots/step-04.md) | [5](ratio-dots/step-05.md) | [6](ratio-dots/step-06.md) | [7](ratio-dots/step-07.md) | [8](ratio-dots/step-08.md) | [9](ratio-dots/step-09.md) | [10](ratio-dots/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](ratio-dots/step-11.md) | [12](ratio-dots/step-12.md) | [13](ratio-dots/step-13.md) | [14](ratio-dots/step-14.md) | [15](ratio-dots/step-15.md) | [16](ratio-dots/step-16.md) | [17](ratio-dots/step-17.md) | [18](ratio-dots/step-18.md) | [19](ratio-dots/step-19.md) | [20](ratio-dots/step-20.md) |
| [21](ratio-dots/step-21.md) | [22](ratio-dots/step-22.md) | [23](ratio-dots/step-23.md) | [24](ratio-dots/step-24.md) | [25](ratio-dots/step-25.md) | [26](ratio-dots/step-26.md) | [27](ratio-dots/step-27.md) | [28](ratio-dots/step-28.md) | [29](ratio-dots/step-29.md) | [30](ratio-dots/step-30.md) |
| [31](ratio-dots/step-31.md) | [32](ratio-dots/step-32.md) | [33](ratio-dots/step-33.md) | [34](ratio-dots/step-34.md) | [35](ratio-dots/step-35.md) | [36](ratio-dots/step-36.md) | [37](ratio-dots/step-37.md) | [38](ratio-dots/step-38.md) | [39](ratio-dots/step-39.md) | [40](ratio-dots/step-40.md) |
| [41](ratio-dots/step-41.md) | [42](ratio-dots/step-42.md) | [43](ratio-dots/step-43.md) | [44](ratio-dots/step-44.md) | [45](ratio-dots/step-45.md) | [46](ratio-dots/step-46.md) | [47](ratio-dots/step-47.md) | [48](ratio-dots/step-48.md) | [49](ratio-dots/step-49.md) | [50](ratio-dots/step-50.md) |
| [51](ratio-dots/step-51.md) | [52](ratio-dots/step-52.md) | [53](ratio-dots/step-53.md) | [54](ratio-dots/step-54.md) | [55](ratio-dots/step-55.md) | [56](ratio-dots/step-56.md) | [57](ratio-dots/step-57.md) | [58](ratio-dots/step-58.md) | [59](ratio-dots/step-59.md) | [60](ratio-dots/step-60.md) |
| [61](ratio-dots/step-61.md) |  |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
