# Anti-XV

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Anti-XV: variant-examples #90](../screenshots/variants/anti-xv.png)

## The rules

[Classic](classic.md) rules, and **two side-by-side cells never add up to 5 or 10**. Nothing is drawn: it is [XV](xv.md) with no marks at all, so every pair of neighbours is a pair without an X or a V. Corner to corner doesn't count.

## On the board

- The board looks like a Classic one; the rule is in the rules card (**⋮ → Rules**).
- Two neighbours that add up to 5 or 10 turn red.
- **Puzzles → ⋮ → New puzzle → Marks → Anti-XV**, at all four levels.

## How to solve it

- **Know the forbidden partners.** 1 can't touch 4 or 9; 2 can't touch 3 or 8; 3 can't touch 2 or 7; 4 can't touch 1 or 6; 6 can't touch 4; 7 can't touch 3; 8 can't touch 2; 9 can't touch 1. A 5 can never touch another 5, but side by side they share a row or column anyway, so 5 is free.
- **A placed digit takes up to two digits from each neighbour.** Next to a 1, the four cells around it lose 4 and 9; that often leaves a cell one digit.
- **6, 7, 8 and 9 have only one partner each.** They are the easiest to place; 1, 2, 3 and 4 have two and get squeezed hardest.

## Worked example

**variant-examples #90**, Anti-XV Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*).

**Step 1: r4c3.** Row 4 has 1, 2, 4, 7 and 9; column 3 has 5 and 8. That leaves 3 and 6. A 6 would sit beside the 4 in r4c2, and 4 + 6 = 10. **r4c3 = 3**.

**Step 2: r4c1.** Row 4 now has 1, 2, 3, 4, 7 and 9; column 1 has 8. That leaves 5 and 6, and again a 6 would make 10 with the 4 in r4c2. **r4c1 = 5**.

**Step 3: r4c5.** Row 4 is down to 6 and 8. An 8 would make 10 with the 2 in r4c6. **r4c5 = 6**.

Nothing on the board said so: each step came from the neighbours alone, which is how the whole puzzle goes.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py anti-xv: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 55 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/anti-xv-walkthrough/step-00.png)

| [1](anti-xv/step-01.md) | [2](anti-xv/step-02.md) | [3](anti-xv/step-03.md) | [4](anti-xv/step-04.md) | [5](anti-xv/step-05.md) | [6](anti-xv/step-06.md) | [7](anti-xv/step-07.md) | [8](anti-xv/step-08.md) | [9](anti-xv/step-09.md) | [10](anti-xv/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](anti-xv/step-11.md) | [12](anti-xv/step-12.md) | [13](anti-xv/step-13.md) | [14](anti-xv/step-14.md) | [15](anti-xv/step-15.md) | [16](anti-xv/step-16.md) | [17](anti-xv/step-17.md) | [18](anti-xv/step-18.md) | [19](anti-xv/step-19.md) | [20](anti-xv/step-20.md) |
| [21](anti-xv/step-21.md) | [22](anti-xv/step-22.md) | [23](anti-xv/step-23.md) | [24](anti-xv/step-24.md) | [25](anti-xv/step-25.md) | [26](anti-xv/step-26.md) | [27](anti-xv/step-27.md) | [28](anti-xv/step-28.md) | [29](anti-xv/step-29.md) | [30](anti-xv/step-30.md) |
| [31](anti-xv/step-31.md) | [32](anti-xv/step-32.md) | [33](anti-xv/step-33.md) | [34](anti-xv/step-34.md) | [35](anti-xv/step-35.md) | [36](anti-xv/step-36.md) | [37](anti-xv/step-37.md) | [38](anti-xv/step-38.md) | [39](anti-xv/step-39.md) | [40](anti-xv/step-40.md) |
| [41](anti-xv/step-41.md) | [42](anti-xv/step-42.md) | [43](anti-xv/step-43.md) | [44](anti-xv/step-44.md) | [45](anti-xv/step-45.md) | [46](anti-xv/step-46.md) | [47](anti-xv/step-47.md) | [48](anti-xv/step-48.md) | [49](anti-xv/step-49.md) | [50](anti-xv/step-50.md) |
| [51](anti-xv/step-51.md) | [52](anti-xv/step-52.md) | [53](anti-xv/step-53.md) | [54](anti-xv/step-54.md) | [55](anti-xv/step-55.md) |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
