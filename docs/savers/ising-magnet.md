# Ising magnet

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The Ising magnet screen saver](../screenshots/saver-ising.png)

The [Ising model](https://en.wikipedia.org/wiki/Ising_model), the physicist's simplest magnet, about 14 frames a second (25 sweeps): 180 × 180 tiny magnets (spins), each a 4-pixel square pointing up (3Blue1Brown's blue) or down (its gold), the edges wrapping around. Neighbours pointing the same way lower the energy, and the temperature shakes them (Metropolis steps: a spin flips if that lowers the energy, else only by chance, likelier the hotter it is). The temperature goes round a 255-second cycle from noise: quenched cold, the spins line up in blue and gold domains that grow and merge; warmed to the critical temperature (about 2.27), the domains fray into patches of every size, a fractal; melted hot, it fizzes into noise; cooled back to critical, the patches come up out of the noise; then cold again, and a fresh start.

Choose it under **Settings → Display → Screen saver** ("Ising magnet"). It is number 28 in `sudoku.db` (`saver_clock`), and devctl's `saver 28` shows it at once.

[← Galaxy collision](galaxy-collision.md) · [Cloth →](cloth.md)
