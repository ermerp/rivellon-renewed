← [Rivellon Renewed](../README.md) · [Windows](install-windows.md) · [Steam Deck](install-steam-deck.md) · [Configuration](configuration.md)

# Help

## Which versions work

| Version of the game | State |
|---|---|
| Steam, 1.0062A | supported; German, English and French tested |
| GOG, 1.0062A | the same version as on Steam, according to Larian; the mod itself is not tested with it yet |
| Russian Steam edition, 1.0061 | best effort: overlay and input work, the texts keep the game's original Cyrillic letters |

## Known issues

- After starting a new game the world can stay black with "Game paused" in a corner – click once into the game to continue.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- While the frame-rate display is on, it can appear in the preview picture of a save made at that time. The same goes for the start banner if you save within its first seconds.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe` (right-click `div.exe` → *Properties* → *Compatibility*).
- With dgVoodoo2 the Steam overlay does not show.

## Common questions

**How do I see that the mod is running?**
For five seconds after the start the banner "Rivellon Renewed v0.02 active" shows in the top-left corner.

**There is no banner on the Steam Deck.**
Check the launch options from the [installation steps](install-steam-deck.md#installing). The very first start after installing the game always runs without the mod.

**Figures and texts are too small.**
The game does not scale its picture: a higher resolution shows more of the world with smaller figures. Set a smaller size with [`[Display] Resolution`](configuration.md#picture-and-movies).

**Can I use my old saves?**
Yes, if they were made with the same version of the game. The mod never changes `config.div` or the savegames you already have, and you can uninstall it at any time.

**I want one thing back as it was.**
Every feature has its own switch: [Configuration](configuration.md).

## Reporting problems

Please open an [issue](https://github.com/ermerp/rivellon-renewed/issues) and attach the logs from the game folder:

- `RivellonRenewed.log` – the last start
- `RivellonRenewed.prev.log` – the one before
- `RivellonRenewed\logs\` – older starts

Say whether you play on Windows or the Deck and which language your game is in.
