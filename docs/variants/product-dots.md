# Product Dots

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Product Dots: variant-examples #89](../screenshots/variants/product-dots.png)

## The rules

[Classic](classic.md) rules, and a **dot** on the line between two side-by-side cells holds their digits **multiplied**: a dot with 12 sits between 3 and 4, or 2 and 6. **Not every pair has its dot**: two neighbours without one can be anything (unlike [Difference Dots](difference-dots.md) or [Kropki](kropki.md), a missing dot says nothing).

## On the board

- A dot is a white circle with its product in it.
- Two neighbours whose digits don't multiply to their dot turn red.
- **Puzzles → ⋮ → New puzzle → Marks → Product Dots**, at all four levels. Easy puzzles have a dot on about a third of the pairs; the harder the level, the fewer dots (about 1 pair in 12 at Expert), and the more the givens do.

## How to solve it

- **Most dots name their pair.** Only 6, 8, 12, 18 and 24 can be made two ways (6 is 1 x 6 or 2 x 3, 24 is 3 x 8 or 4 x 6); every other product is one pair of digits, in one order or the other.
- **A known neighbour fixes the other.** With one cell filled, the dot leaves the other exactly one digit (12 next to a 3 is 4), or none, which rules the digit out.
- **Odd products, big products.** An odd product means both digits are odd; a product with 5 or 7 in it (5, 10, 15, 35, 40 ...) puts a 5 or a 7 on one side of the dot, and 56, 63 and 72 put two of 7, 8 and 9 side by side.

## Worked example

**variant-examples #89**, Product Dots Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The dots are in the screenshot.

**Step 1: r3c3.** Row 3 has 1, 2, 3, 7 and 8; box 1 has 6 and 9. That leaves 4 and 5. A dot with 32 joins r3c3 to the 8 in r3c2: 32 is 8 x 4. **r3c3 = 4**.

**Step 2: r3c7.** Row 3 now has 1, 2, 3, 4, 7 and 8. That leaves 5, 6 and 9. A dot with 35 joins it to the 7 in r3c6: 35 is 7 x 5. **r3c7 = 5**.

**Step 3: r7c7.** Row 7 has 3, 4, 7, 8 and 9; column 7 has the new 5; box 9 has 6. That leaves 1 and 2. A dot with 6 joins it to the 3 in r7c6: 6 is 3 x 2. **r7c7 = 2**.

The dots mostly work like this: next to a filled cell, a dot leaves one digit, and the usual rules only have to agree.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py product-dots: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 57 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/product-dots-walkthrough/step-00.png)

| [1](product-dots/step-01.md) | [2](product-dots/step-02.md) | [3](product-dots/step-03.md) | [4](product-dots/step-04.md) | [5](product-dots/step-05.md) | [6](product-dots/step-06.md) | [7](product-dots/step-07.md) | [8](product-dots/step-08.md) | [9](product-dots/step-09.md) | [10](product-dots/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](product-dots/step-11.md) | [12](product-dots/step-12.md) | [13](product-dots/step-13.md) | [14](product-dots/step-14.md) | [15](product-dots/step-15.md) | [16](product-dots/step-16.md) | [17](product-dots/step-17.md) | [18](product-dots/step-18.md) | [19](product-dots/step-19.md) | [20](product-dots/step-20.md) |
| [21](product-dots/step-21.md) | [22](product-dots/step-22.md) | [23](product-dots/step-23.md) | [24](product-dots/step-24.md) | [25](product-dots/step-25.md) | [26](product-dots/step-26.md) | [27](product-dots/step-27.md) | [28](product-dots/step-28.md) | [29](product-dots/step-29.md) | [30](product-dots/step-30.md) |
| [31](product-dots/step-31.md) | [32](product-dots/step-32.md) | [33](product-dots/step-33.md) | [34](product-dots/step-34.md) | [35](product-dots/step-35.md) | [36](product-dots/step-36.md) | [37](product-dots/step-37.md) | [38](product-dots/step-38.md) | [39](product-dots/step-39.md) | [40](product-dots/step-40.md) |
| [41](product-dots/step-41.md) | [42](product-dots/step-42.md) | [43](product-dots/step-43.md) | [44](product-dots/step-44.md) | [45](product-dots/step-45.md) | [46](product-dots/step-46.md) | [47](product-dots/step-47.md) | [48](product-dots/step-48.md) | [49](product-dots/step-49.md) | [50](product-dots/step-50.md) |
| [51](product-dots/step-51.md) | [52](product-dots/step-52.md) | [53](product-dots/step-53.md) | [54](product-dots/step-54.md) | [55](product-dots/step-55.md) | [56](product-dots/step-56.md) | [57](product-dots/step-57.md) |  |  |  |

Solved.

<!-- /walkthrough -->
