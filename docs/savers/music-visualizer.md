# Music visualizer

[← All screen savers](README.md) · [Settings → Display](../features-settings-display.md) · [Features](../features.md)

![The music visualizer screen saver](../screenshots/saver-viz.png)

What the microphones hear, in the style of a music player's visualizer: put music on near the board and the picture moves with it. Each frame, the last picture is warped a little (zoomed, turned, swirled, rippled or lifted), dimmed, and the sound drawn over it, so everything drawn leaves trails that stream away. The colours are 3Blue1Brown's (blue, teal, green, yellow, gold, red, pink), cycling slowly and running along each stroke.

It has four looks, each shown for 20 seconds and then blended into the next over 3:

- **Tunnel**: the waveform drawn round a ring (mirrored left and right), the picture zooming outwards, so the rings stream out of a tunnel.
- **Whirlpool**: the spectrum, 60 Hz to 8 kHz in 32 bands, as spokes around the middle (mirrored), the picture swirling inwards.
- **Smoke**: the waveform across the bottom, the picture rising and rippling like smoke.
- **Flower**: a phase portrait (each sample against the one 1 ms later) drawn four times round, the picture slowly turning and growing.

How the sound is read:

- **The waveform** starts at a rising zero crossing, as an oscilloscope triggers, so a steady tone stands still. Its scale follows the loudest sound of the last second or so, so quiet music fills the picture as much as loud. It never goes below about -38 dBFS, so a silent room shows a calm, nearly flat line.
- **The beats**: the bass (50 to 200 Hz) jumping to twice its recent level, at most one beat every 0.28 s. A held bass note is one beat. A beat kicks the zoom and moves the colours on to the next one.
- Strokes are brighter the louder the sound is.
- **In silence** a slow idle wave joins the sound's (and the spokes sway a little), so a quiet room still shows a moving picture. It fades out as the sound comes in and is gone by about -45 dBFS, so music is drawn as heard. (The screenshot above is the idle Flower in a quiet room.)

The microphones (MIC1 and MIC2 averaged) are read 10 ms at a time; each picture takes the latest 1024 samples, so it shows the sound of the moment. **Gibberlink**, which listens to the same microphones, pauses while the saver shows and comes back afterwards. So does Tools' Spectrum analyzer or Note spectrum, if it was open underneath. Home → Sounds fades out under every screen saver except Dark, so the visualizer shows the room's sound, not the board's.

The picture is 240 x 240 pixels with 8 bits a colour, so the trails fade smoothly. The P4's PPA (its 2D accelerator) scales it up three times into the screen's picture. A picture takes about 35 ms on core 0, and the screen shows 18 to 19 a second, as fast as LVGL can put a full-screen picture on the panel. (At 360 x 360 the warp alone took 45 ms: the PSRAM, shared with the display, moves only about 25 MB a second while the screen refreshes.)

The picture and the sound are in `src/saver_viz_core.c`, the microphones and the drawing in `src/ui_saver_viz.c`.

Choose it under **Settings → Display → Screen saver** ("Music visualizer"). It is number 34 in `sudoku.db` (`saver_clock`), and devctl's `saver 34` shows it at once.

[← Galton board](galton-board.md) · [Life →](life.md)
