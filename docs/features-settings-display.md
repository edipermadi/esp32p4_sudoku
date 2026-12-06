# Settings → Display

[← README](../README.md) · [Features](features.md) · [How to play](how-to-play.md) · [Data & storage](data.md) · [Building](building.md) · [Development](development.md) · [Remote control](devctl.md)

Settings tabs: [Network](features-settings-network.md) · [Display](features-settings-display.md) · [Sound](features-settings-sound.md) · [Game](features-settings-game.md) · [Data](features-settings-data.md). All the tabs at a glance: [Settings](features-settings.md).

| **Settings → Display** |
|---|
| ![Settings, Display tab](screenshots/settings-display.png) |

- **Light and dark mode**: switch between colour schemes under **Settings → Dark mode**.
- **Accent colour**: **Settings → Accent colour** picks Blue (the default), Teal, Green, Purple or Pink for buttons, the selected cell, the same-digit and row/column highlights and your digits, in both schemes.
- **Colour-blind friendly**: **Settings → Display → Colour-blind friendly** swaps red and green, which look alike to most colour-blind people, for the Okabe-Ito colours: mistakes in vermillion (orange-red), solved puzzles and finished boards in bluish green, the game in progress in yellow-orange. They differ from each other and from the blue of your digits in lightness as well as hue. Both light and dark mode have their own shades.
- **Digit size**: **Settings → Display → Digit size** (see [Playing a game](features-game.md)).
- **Screen timeout**: after a while without a touch the game pauses, the screen goes black and the backlight turns off, so a still image can't burn in. Tap anywhere to wake it. The waking tap doesn't press anything. Set the timeout under **Settings → Screen off after**: 1, 2, 5 (default), 10, 15 or 30 minutes, or Never.
- **Lock screen**: **Settings → Display → Lock screen** (Off, Swipe or PIN). The lock button on the home screen (left of the power button) locks at once: the screen goes dark and comes back locked at the next tap (with the setting Off, it locks with a swipe). When the setting is on, the screen also comes back from its timeout locked: a lock icon, the time, the date and who is playing, and either "Swipe up to unlock" (the time follows the finger; swipe far enough) or a 4-digit PIN on a keypad. Choosing PIN asks for the PIN twice; **Lock PIN → Change** sets a new one. After 5 wrong PINs the keypad waits 30 seconds. It is meant to keep little fingers out of a game, not to secure anything: the PIN is kept as plain text in `sudoku.db` (`settings.lock_pin`, with `lock_mode` 0 Off, 1 Swipe, 2 PIN), and pressing **RESET** starts the board unlocked (the lock only comes with a timeout), which is also the way back in with a forgotten PIN.
- **Night mode**: **Settings → Display → Night mode** on: between the **Night hours** (22:00 to 07:00 by default, local time; the hours may span midnight) the screens turn dark and the backlight goes down to the **Night brightness** (20 % by default, never above the day's). At the end of the night the day's look comes back. It needs the clock (Wi-Fi). Only the switch-over changes things, so dark mode or brightness changed by hand during the night stay until morning; the Dark mode switch shows what's on screen. Waking from the screen saver uses the night brightness too.
- **Screen saver**: **Settings → Display → Screen saver** and **Screen saver for**: Dark, or one of 34 others (clocks, animations, cellular automata, a 3D maze, a snake, an hourglass, a Galton board, a music visualizer of what the microphones hear ...), with a picture of each: [Settings → Display → Screen saver](savers/README.md).
