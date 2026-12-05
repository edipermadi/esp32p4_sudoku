# Excitable medium

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The excitable medium screen saver](../screenshots/saver-excitable.png)

Each spark sends out a yellow ring with a tail from gold through red, pink and purple to deep blue; rings meet and annihilate, like ripples from raindrops.

**Rule:** Greenberg-Hastings: a resting cell is excited by an excited neighbour, or now and then by itself, a spark; then it goes through 10 refractory states back to rest.

It runs on the same 120 × 120 grid of dots as [Life](life.md), 10 generations a second, and starts again from a new random start after 900 generations (90 seconds), or sooner if it dies out. The Life-like ones are blue with yellow newborns and dead cells fading through deep blue. Life, [Brian's Brain](brians-brain.md), [Langton's ant](langtons-ant.md) and the other 2D automata all run on one engine (`saver_automata_core.c`).

Choose it under **Settings → Display → Screen saver** ("Excitable medium"). It is number 13 in `sudoku.db` (`saver_clock`), and devctl's `saver 13` shows it at once.

[← Rock paper scissors](rock-paper-scissors.md) · [Day & Night →](day-and-night.md)
