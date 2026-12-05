# Checkers

[← All games](README.md) · [Features](../features.md) · [Tools & system monitor](../features-system.md)

![Checkers: 2 players, an opening with a jump each, red picked to jump again](../screenshots/checkers.png)

An 8 × 8 board with twelve pieces a side on the dark squares: red along the bottom, white along the top. Red moves first. A piece (a man) moves one square forward on a slant to an empty dark square; it takes a piece of the other side by jumping over it to the empty square beyond, and goes on jumping while it can, in one move. A jump is a must: when one is there you have to take it (any of them, not necessarily the longest). A man that reaches the far row becomes a king (a gold ring), and the move ends there; a king moves and jumps backwards too. The side left with no piece or no move loses; 80 moves without a jump or a man moving is a draw.

Tap one of your pieces to pick it: the squares it can go to get a dot (only the pieces that can jump, when one has to). Tap a dot to move; a multiple jump goes to its last square, and the piece slides there hop by hop, each piece it jumps disappearing as it passes. Tapping a piece that can't move plays the error sound, and the line over the board says why ("you must jump"). The squares the last move went from and to are shaded lighter.

The tabs pick the opponent, as in Four in a row: **2 players**, or the board (white) at **Easy** (it looks two moves ahead, and now and then slips), **Medium** (six moves ahead, jumps followed to the end) or **Hard** (as deep as it gets in 100,000 positions: about a second and a quarter a move). **↺** takes back the last move (against the board, back to your last turn); **⟳** starts a new game, the other side beginning; changing the opponent starts a new game, red first. The board searches in a task on core 0, so the screen and Sounds carry on meanwhile.

[← Mancala](mancala.md) · [Sea battle →](sea-battle.md)
