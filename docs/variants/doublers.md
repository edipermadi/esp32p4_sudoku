# Doublers

[← All variants](README.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

![Doublers: variant-examples #95](../screenshots/variants/doublers.png)

## The rules

[Killer](killer.md) rules: **cages** (dashed outlines) whose digits add up to the small number in the corner, no digit repeated in a cage, and Classic's rows, columns and boxes. Then the twist:

- In **each row, each column and each box, exactly one cell is a doubler**: its digit **counts twice** in its cage's sum.
- The nine doublers hold **nine different digits**.
- The doublers **aren't marked**. Finding them is the puzzle: a sum too big for its cells' digits needs a doubler in it, one too small for them can't have one.

A cage of 3 cells with a doubler 9, a 2 and a 4 adds up to 9 + 9 + 2 + 4 = 24. Every cell is in a cage, so the sums add up to 405 for the digits plus 45 for the doublers: 450.

## On the board

- Cages are drawn as in Killer. Nothing shows which cells are doublers, not even when the puzzle is solved.
- **Hold a cell** to colour it (handy for the doublers you've found), and to see the ways its cage can add up: a doubled digit is written twice, `1+5+5` for a sum of 11 in three cells.
- A cage over its sum turns red. So does a full cage short of its sum, unless some of its digits, doubled, make up the rest (no two of them in one row, column or box).
- The hints work each cage out every way it can be filled, each cell once or twice, and name the doublers found so far: "The cage at row 1, column 2 adds up to 18, a doubler counted twice (with row 2, column 3 its doubler): with what's in it and around it, its empty cells can only be 4, 8". Doublers the digits so far already fix are taken as known: a cage's sum, or a row, column or box with one cell left that can be its doubler.
- **Puzzles → ⋮ → New puzzle → Clues → Doublers**, at all four levels. Easy and Medium cages are 2 or 3 cells, Hard and Expert up to 4.

## How to solve it

- **Compare a cage with what plain digits can make:** two cells make 3 to 17, three cells 6 to 24. A sum above that needs a doubler inside. A sum the cells can make plainly may still hide one, so check both ways.
- **A doubler rules out its row, column and box:** once you know one, no other cell there is a doubler. Its digit can't double anywhere else either.
- **One cell left:** a row, column or box needs its doubler. When every other cell in it is ruled out (in a cage that can't take one, or seeing a doubler), the last one is it.
- **The rule of 45, adjusted:** a row, column or box adds up to 45 plus its doubler's digit. If cages cover a box exactly, their sums add up to 45 plus that box's doubler.

## Worked example

**variant-examples #95**, Doublers Easy (see [Classic](classic.md#worked-example-the-whole-puzzle) for how to import the examples; cells are written r*row*c*column*). It has twelve givens. Two cages in the top-left box start it:

- a cage of **14** over r1c1, r2c1 (a given 6) and r2c2;
- a cage of **18** over r1c2, r1c3 and r2c3 (a given 3).

Box 1 already holds 6 and 3. Row 1 has a 2 (r1c7) and column 2 a 1 (r4c2) and a 2 (r6c2).

**Step 1: the 14 cage has no doubler.** Without the 6, r1c1 and r2c2 must make 8.

- Plain, 8 is 1 + 7, 2 + 6 or 3 + 5. Box 1 already has the 6 and the 3, which leaves only 1 + 7.
- If the 6 were the doubler, 12 of the 14 would be gone, and two different digits can't make 2.
- If r1c1 doubled (2 × r1c1 + r2c2 = 8), it would be 1 with a 6, 2 with a 4, or 3 with a 2. The 6 and the 3 are taken, and r1c1 can't be 2 (row 1 has one).
- If r2c2 doubled (r1c1 + 2 × r2c2 = 8), r2c2 would be 1, 2 or 3. That needs a 6, a 4 or a 2 beside it, and every one fails: the 6 is taken, column 2 has a 2, and box 1 has the 3.

So the cage is plain: 1 and 7. r2c2 can't be 1 (column 2 has one), so **r1c1 = 1** and **r2c2 = 7**.

**Step 2: the 18 cage's doubler is its 3.** r1c2 and r1c3 must make 15 without the 3.

- Plain, 15 is 6 + 9 or 7 + 8. Box 1 now holds 1, 3, 6 and 7, so neither works.
- If r1c2 or r1c3 doubled, 2 × one + the other = 15: the doubled one 3 with a 9, 4 with a 7, 5 with a 5, 6 with a 3 or 7 with a 1. Each repeats a digit or uses one box 1 already has.
- Both can't double: they share a row.
- If the given 3 doubles, r1c2 + r1c3 = 12. That's 4 + 8 (3 + 9 and 5 + 7 clash with box 1).

So **r2c3 is a doubler**: the 4 and the 8 go in r1c2 and r1c3 (8 then 4, as the rest of the puzzle settles). And one doubler says a lot about the others:

- no other cell in row 2, column 3 or box 1 is a doubler;
- no other doubler is a 3.

That's how Doublers goes: each cage is checked both ways, plain and with a doubler, and every doubler found clears its row, column and box for the rest.
