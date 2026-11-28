# Difference Dots

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Difference Dots: variant-examples #83](../screenshots/variants/difference-dots.png)

## The rules

[Classic](classic.md) rules, and a **dot** on the line between two side-by-side cells says **how far apart** their digits are: a dot with a 5 sits between 3 and 8 (or 8 and 3). A **plain dot** means 1 apart. **Every pair 1 apart has its dot**, so two neighbours without a dot are never 1 apart; most dots are plain, and only a few show a bigger difference.

## On the board

- Plain dots are small white circles; a dot with its difference in it is a larger one.
- Two neighbours that break their dot (or are 1 apart with none) turn red.
- **Puzzles → ⋮ → New puzzle → Marks → Difference**, at all four levels. Like [Kropki](kropki.md), the dots say a lot: from Medium on, a puzzle keeps only 3 to 5 givens.

## How to solve it

- **No dot is a clue.** Without a dot, a neighbour of 4 isn't 3 or 5. Next to a given, that rules out two digits on every side without a dot.
- **Big differences leave few pairs.** An 8 dot is 1 and 9; a 7 dot 1-8 or 2-9; a 6 dot 1-7, 2-8 or 3-9. Pin one cell and the other follows.
- **Plain dots chain.** A run of plain dots is a run of digits going up or down by 1 at each step, or turning back; in a row or box, no digit repeats, so a chain of three such dots is four consecutive digits.

## Worked example

**variant-examples #83**, Difference Dots Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). The dots are in the screenshot.

**Step 1: the 3 in box 2.** The 3 in r7c6 rules out r2c6 and r3c6. r1c4 has no dot to the 4 in r1c5, so it isn't 3 or 5. r2c4 has a plain dot to the 1 in r3c4, so it's 2. **r2c5 = 3**.

**Step 2: the 5 in box 3.** The 5s in r1c6 and r2c3 rule out rows 1 and 2 of the box. r3c9 has a dot with 6 to the 9 in r3c8, so it's 3. **r3c7 = 5**.

**Step 3: the 3 in box 5.** The new 3 in r2c5 and the 3 in r7c6 rule out columns 5 and 6. r6c4 has a dot with 2 to the 6 in r5c4, so it's 4 or 8. **r4c4 = 3**.

## The whole puzzle, step by step

<!-- walkthrough -->
<!-- Written by tools/walkthrough.py difference-dots: edit the script, not this part. -->

The whole puzzle, from the start to the last cell: 61 steps, each one a single (one place left for a digit, or one digit left for a cell), taken in the order a box's single comes first, so not quite the order of the worked example above. Each step has a page of its own, with **Previous** and **Next**: pick its number below. In each picture, the unit the step looks at is tinted yellow (for a cell with one digit left: its row, column and box), the new digit is on green, the digits that rule cells out have an **orange ring**, and the empty cells they rule out a **red cross**. Givens are on grey, digits from earlier steps in blue.

![The start](../screenshots/variants/difference-dots-walkthrough/step-00.png)

| [1](difference-dots/step-01.md) | [2](difference-dots/step-02.md) | [3](difference-dots/step-03.md) | [4](difference-dots/step-04.md) | [5](difference-dots/step-05.md) | [6](difference-dots/step-06.md) | [7](difference-dots/step-07.md) | [8](difference-dots/step-08.md) | [9](difference-dots/step-09.md) | [10](difference-dots/step-10.md) |
|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [11](difference-dots/step-11.md) | [12](difference-dots/step-12.md) | [13](difference-dots/step-13.md) | [14](difference-dots/step-14.md) | [15](difference-dots/step-15.md) | [16](difference-dots/step-16.md) | [17](difference-dots/step-17.md) | [18](difference-dots/step-18.md) | [19](difference-dots/step-19.md) | [20](difference-dots/step-20.md) |
| [21](difference-dots/step-21.md) | [22](difference-dots/step-22.md) | [23](difference-dots/step-23.md) | [24](difference-dots/step-24.md) | [25](difference-dots/step-25.md) | [26](difference-dots/step-26.md) | [27](difference-dots/step-27.md) | [28](difference-dots/step-28.md) | [29](difference-dots/step-29.md) | [30](difference-dots/step-30.md) |
| [31](difference-dots/step-31.md) | [32](difference-dots/step-32.md) | [33](difference-dots/step-33.md) | [34](difference-dots/step-34.md) | [35](difference-dots/step-35.md) | [36](difference-dots/step-36.md) | [37](difference-dots/step-37.md) | [38](difference-dots/step-38.md) | [39](difference-dots/step-39.md) | [40](difference-dots/step-40.md) |
| [41](difference-dots/step-41.md) | [42](difference-dots/step-42.md) | [43](difference-dots/step-43.md) | [44](difference-dots/step-44.md) | [45](difference-dots/step-45.md) | [46](difference-dots/step-46.md) | [47](difference-dots/step-47.md) | [48](difference-dots/step-48.md) | [49](difference-dots/step-49.md) | [50](difference-dots/step-50.md) |
| [51](difference-dots/step-51.md) | [52](difference-dots/step-52.md) | [53](difference-dots/step-53.md) | [54](difference-dots/step-54.md) | [55](difference-dots/step-55.md) | [56](difference-dots/step-56.md) | [57](difference-dots/step-57.md) | [58](difference-dots/step-58.md) | [59](difference-dots/step-59.md) | [60](difference-dots/step-60.md) |
| [61](difference-dots/step-61.md) |  |  |  |  |  |  |  |  |  |

Solved.

<!-- /walkthrough -->
