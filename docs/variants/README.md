# Variants

[← README](../../README.md) · [Features](../features.md) · [Puzzles](../features-puzzles.md) · [How to play](../how-to-play.md)

Every Sudoku variant the board can make, each on its own page: the rules, what it looks like on the board, how to solve it, and a worked example step by step. Make any of them with **Puzzles → ⋮ → New puzzle**, at Easy, Medium, Hard or Expert (Kids 4×4: Easy and Medium).

The worked examples use the <!-- gen:variant-count -->94<!-- /gen:variant-count --> puzzles in [`variant-examples.sdx`](../variant-examples.sdx), one per variant, and each page's screenshot is that puzzle on the board. To follow along, copy the file to the `puzzles` folder on the card (over **USB drive**, or the card in a computer), then **Files → puzzles → variant-examples.sdx → Import**: they land in **Puzzles → Imported → variant-examples**, numbered as below. The file is made by `make -C tests examples` ([tools/variant_examples.c](../../tools/variant_examples.c)), which picks each puzzle so that its first steps need the variant's own rule, and prints the steps with their reasons. The screenshots come from `python3 tools/variant_shots.py --port /dev/ttyACM1` (all of them, or `... kropki` for one), with the file imported. Every page also has the whole puzzle solved step by step to the end: a list of its steps, each on a page of its own with a picture and **Previous** / **Next** links (in `docs/variants/<page>/`), written and drawn by `python3 tools/walkthrough.py --all`.

| # | Variant | The extra rule |
|---|---|---|
| 1 | [Classic](classic.md) | Rows, columns and 3×3 boxes hold 1–9 once each (the base for all the others) |
| 2 | [X-Sudoku](x-sudoku.md) | Both long diagonals too |
| 3 | [Mini 6×6](mini-6x6.md) | 6×6 grid, 2×3 boxes, digits 1–6 |
| 4 | [Hyper](hyper.md) | Four extra 3×3 windows |
| 5 | [Jigsaw](jigsaw.md) | Irregular regions instead of boxes |
| 6 | [Killer](killer.md) | Cages with sums, no repeats in a cage |
| 7 | [Anti-Knight](anti-knight.md) | No repeat a knight's move apart |
| 8 | [Even-Odd](even-odd.md) | Shaded cells even, ringed cells odd |
| 9 | [Consecutive](consecutive.md) | A bar between every pair 1 apart, none elsewhere |
| 10 | [Thermo](thermo.md) | Digits rise along each thermometer |
| 11 | [Sandwich](sandwich.md) | Sum of the digits between each line's 1 and 9 |
| 12 | [Kids 4×4](kids-4x4.md) | 4×4 grid, 2×2 boxes, digits 1–4 |
| 13 | [Anti-King](anti-king.md) | No repeat in touching cells, corners included |
| 14 | [Non-Consecutive](non-consecutive.md) | No side-by-side digits 1 apart |
| 15 | [Disjoint Groups](disjoint-groups.md) | The same place in every box holds 1–9 |
| 16 | [Asterisk](asterisk.md) | Nine cells in an asterisk shape |
| 17 | [Kropki](kropki.md) | White dot: 1 apart; black dot: double; no dot: neither |
| 18 | [XV](xv.md) | X: sum 10; V: sum 5; no mark: neither |
| 19 | [Greater-Than](greater-than.md) | Signs inside each box point to the smaller digit |
| 20 | [Quadruple](quadruple.md) | Circles list digits among the four cells around them |
| 21 | [Arrow](arrow.md) | The digits on an arrow's shaft add up to its circle |
| 22 | [Renban](renban.md) | Each purple line holds a run of consecutive digits, in any order |
| 23 | [German Whispers](german-whispers.md) | Neighbours on a green line differ by 5 or more |
| 24 | [Skyscraper](skyscraper.md) | A clue says how many buildings are seen from it |
| 25 | [Little Killer](little-killer.md) | A clue with an arrow is the sum along that diagonal |
| 26 | [Palindrome](palindrome.md) | Each grey line reads the same from both ends |
| 27 | [Region Sum Lines](region-sum-lines.md) | A blue line adds up to the same in each box it passes through |
| 28 | [X-Sums](x-sums.md) | A clue is the sum of a line's first X digits, X being the first |
| 29 | [Zipper Lines](zipper-lines.md) | Cells mirrored about a pink line's middle add up to the same total |
| 30 | [Frame](frame.md) | A clue is the sum of a line's first three digits |
| 31 | [Between Lines](between-lines.md) | Digits on a line lie strictly between its two circles' |
| 32 | [Entropic Lines](entropic-lines.md) | Any three in a row on a line: a low, a middle and a high digit |
| 33 | [Modular Lines](modular-lines.md) | Any three in a row on a line: one each of 1 4 7, 2 5 8 and 3 6 9 |
| 34 | [Center Dot](center-dot.md) | The nine box centres hold 1–9 |
| 35 | [Outside Sudoku](outside-sudoku.md) | A clue lists digits among a line's first three cells |
| 36 | [Rossini](rossini.md) | An arrow: a line's first three rise that way; no arrow: they don't |
| 37 | [Diagonal Non-Consecutive](diagonal-non-consecutive.md) | No digits 1 apart in cells touching at a corner |
| 38 | [Dutch Whispers](dutch-whispers.md) | Neighbours on an amber line differ by 4 or more |
| 39 | [Parity Lines](parity-lines.md) | Neighbours on a red line are one odd, one even |
| 40 | [Slow Thermo](slow-thermo.md) | Digits rise or stay the same along each thermometer |
| 41 | [Fortress](fortress.md) | Each grey cell is bigger than its white neighbours |
| 42 | [Argyle](argyle.md) | No repeat along eight diagonal lines in an argyle pattern |
| 43 | [Nabner](nabner.md) | No two digits on a brown line the same or 1 apart |
| 44 | [Numbered Rooms](numbered-rooms.md) | A clue is the digit in a line's X-th cell, X being the first |
| 45 | [Sum Skyscrapers](sum-skyscrapers.md) | A clue is the sum of the buildings seen from it |
| 46 | [Lockout Lines](lockout-lines.md) | A line's diamonds are 4+ apart, the digits between outside their range |
| 47 | [Sumless Killer](sumless-killer.md) | Cages without sums: no repeat in a cage |
| 48 | [Double Arrow](double-arrow.md) | A line's two circles add up to the digits between them |
| 49 | [Diagonal Consecutive](diagonal-consecutive.md) | A bar across a corner: those two are 1 apart; no bar: they aren't |
| 50 | [10 Lines](10-lines.md) | A green line splits into runs that each add up to 10 |
| 51 | [Girandola](girandola.md) | Nine pinwheel cells hold 1–9 |
| 52 | [159 Sudoku](159-sudoku.md) | Columns 1, 5 and 9 say where each row's 1, 5 and 9 are |
| 53 | [Product Killer](product-killer.md) | A cage's digits multiply to its number |
| 54 | [Extra Regions](extra-regions.md) | No repeat in a shaded region |
| 55 | [Anti-Diagonal](anti-diagonal.md) | Each long diagonal holds at most three different digits |
| 56 | [Pill Arrows](pill-arrows.md) | A two-cell pill, read as a number, is the sum of its arrow's shaft |
| 57 | [Odd/Even Skyscrapers](odd-even-skyscrapers.md) | A clue counts the odd (ringed) or even (shaded) buildings seen |
| 58 | [Chess Sudoku](chess-sudoku.md) | No repeat a knight's move apart, nor in cells that touch |
| 59 | [Magic Square](magic-square.md) | The centre box's rows, columns and diagonals add up to 15 |
| 60 | [Average Lines](average-lines.md) | A line's circle is the average of its other digits |
| 61 | [Dutch Flatmates](dutch-flatmates.md) | Every 5 has a 1 right above it or a 9 right below it |
| 62 | [Mathrax](mathrax.md) | A circle's clue: both diagonal pairs of its four cells add, differ, multiply or divide to it |
| 63 | [Point Symmetry](point-symmetry.md) | Cells mirrored through the centre add up to 10 |
| 64 | [Before Nine](before-nine.md) | A clue is the sum of the digits between it and the 9 |
| 65 | [Quadro](quadro.md) | Every 2×2 block holds an odd and an even digit |
| 66 | [Anti-Queen 9s](anti-queen-9s.md) | No two 9s share a diagonal |
| 67 | [Next to Nine](next-to-nine.md) | A clue lists the digits right beside its row's or column's 9 |
| 68 | [Clone Sudoku](clone-sudoku.md) | Shaded areas of the same shape hold the same digits |
| 69 | [Search Nine](search-nine.md) | An arrow's digit is how many cells away its row's or column's 9 is |
| 70 | [Battlefield](battlefield.md) | A clue is the sum where a line's first X and last Y cells overlap, or between them |
| 71 | [Sequence Lines](sequence-lines.md) | Along a line the digits go up or down by the same step |
| 72 | [Battenburg](battenburg.md) | A mark where four cells meet: their odd and even digits make a checkerboard; no mark, no checkerboard |
| 73 | [Mini 8×8](mini-8x8.md) | An 8×8 board with 2×4 boxes and the digits 1-8 |
| 74 | [Jigsaw 7×7](jigsaw-7x7.md) | A 7×7 board with seven irregular regions and the digits 1-7 |
| 75 | [Jigsaw 6×6](jigsaw-6x6.md) | A 6×6 board with six irregular regions and the digits 1-6 |
| 76 | [Jigsaw 8×8](jigsaw-8x8.md) | An 8×8 board with eight irregular regions and the digits 1-8 |
| 77 | [Weak Palindrome](weak-palindrome.md) | Cells mirrored about a line's middle are both odd or both even |
| 78 | [Calcudoku Killer](calcudoku-killer.md) | Cages with a sign: their digits add, multiply, differ or divide to make the number |
| 79 | [Jigsaw 5×5](jigsaw-5x5.md) | A 5×5 board with five irregular regions and the digits 1-5 |
| 80 | [Prime Sudoku](prime-sudoku.md) | Shaded cells hold a prime (2 3 5 7), ringed cells a digit that isn't one |
| 81 | [Count Circles](count-circles.md) | A digit in a circle is how many circles hold that digit |
| 82 | [Kropki Lines](kropki-lines.md) | Neighbours along a line are 1 apart or one is double the other |
| 83 | [Difference Dots](difference-dots.md) | A dot says how far apart two cells are; no dot: not 1 apart |
| 84 | [High-Low](high-low.md) | Shaded cells hold 1-4, ringed cells 6-9 |
| 85 | [Toroidal Sudoku](toroidal-sudoku.md) | A Jigsaw whose regions wrap around the edges of the board |
| 86 | [Local Min/Max](local-min-max.md) | A grey cell is bigger than each neighbour, a blue cell smaller |
| 87 | [Miracle](miracle.md) | Chess Sudoku and Non-Consecutive together: no repeat a knight's or king's move apart, no neighbours 1 apart |
| 88 | [Same Difference Lines](same-difference-lines.md) | Every two neighbours along a line are the same distance apart |
| 89 | [Product Dots](product-dots.md) | A dot holds its two cells' digits multiplied; no dot says nothing |
| 90 | [Anti-XV](anti-xv.md) | Two side-by-side cells never add up to 5 or 10 |
| 91 | [Jigsaw X](jigsaw-x.md) | A Jigsaw whose two long diagonals also hold 1-9 |
| 92 | [Ratio Dots](ratio-dots.md) | A dot's N: one digit is N times the other; no dot says nothing |
| 93 | [Percent Sudoku](percent-sudoku.md) | The anti-diagonal and two 3×3 windows, a % sign, also hold 1-9 |
| 94 | [Clockface](clockface.md) | Round a white circle the digits rise clockwise, round a black one anticlockwise |

Cells are written r*row*c*column*, counted from the top left: r1c3 is row 1, column 3.
