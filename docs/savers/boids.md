# Boids

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The boids screen saver](../screenshots/saver-boids.png)

A flock of 120 birds, 25 frames a second, each a bright dot drawing a fading trail. Each bird follows three rules about the neighbours it sees (keep a little apart, fly the way they fly, head for their middle), wanders a little and turns back before the edges; out of that, flocks form, merge, split and sweep around. Each bird is blue, green or yellow and now and then takes the colour of a neighbour it sees, so a flock comes to one colour and flocks that meet fight it out (a change blends over half a second); once in a while a bird takes up another colour, which spreads or dies out. Two red hawks, bigger and a little faster than a cruising bird, chase the bird nearest each; birds that see a hawk flee it, faster than they cruise, so flocks burst apart and regroup.

Choose it under **Settings → Display → Screen saver** ("Boids"). It is number 6 in `sudoku.db` (`saver_clock`), and devctl's `saver 6` shows it at once.

[← Attractor](attractor.md) · [Lissajous →](lissajous.md)
