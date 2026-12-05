# Five in a row

[← All games](README.md) · [Features](../features.md) · [Tools & system monitor](../features-system.md)

![Five in a row: black's five across, ringed](../screenshots/five.png)

A 15 x 15 board of points; take turns putting a stone on an empty point, and five or more of your colour in a line (across, up or slanted) wins (a line of six counts too). The points are close together for a finger, so a stone takes two taps: the first marks the point with a see-through stone, a tap on the mark puts it down, and a tap elsewhere moves the mark. The tabs pick the opponent, as in Four in a row: **2 players**, or the board at **Easy** (it looks only at its own move, picks among the three most promising, and misses a block now and then), **Medium** (three moves ahead) or **Hard** (it first looks for a win by fours alone, each move a four the other side must block, and otherwise searches as deep as it gets in about a second). Against the board you're black. **↺** takes back the last move (against the board, its reply too); **⟳** starts a new game, the other colour beginning; changing the opponent starts a new game, black first. The last stone has a red dot, the winning line a red ring round each stone. The board thinks in a task on core 0, about a second a move on Hard, so the screen and Sounds carry on meanwhile.

[← Lights Out](lights-out.md) · [Mancala →](mancala.md)
