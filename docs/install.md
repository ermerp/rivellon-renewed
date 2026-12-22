← [Documentation](README.md)

# Installation in detail

The steps themselves are in the README: [Windows](../README.md#windows), [Steam Deck](../README.md#steam-deck). This page explains what lies behind them, and how to change settings, update and uninstall.

## Which versions work

| Version of the game | State |
|---|---|
| Steam, 1.0062A | supported; German, English and French tested |
| GOG | should be the same build, not tested yet |
| Russian Steam edition, 1.0061 | best effort: overlay and input work, the texts keep the game's original Cyrillic letters |

Windows 10/11, or a Steam Deck with Proton. A Steam Machine is expected to work like the Steam Deck but is not tested.

## What the Windows setup does

`RivellonRenewed-Setup.cmd` with choice **1** downloads [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2) 2.87.6 from its official release, checks it (SHA-256) and puts its files into the game folder. No administrator rights are needed.

Without dgVoodoo2 the mod works too, with the game's own full screen. The Steam Deck does not need dgVoodoo2.

The mod sets dgVoodoo2's options (watermark off, borderless full screen, scaling) at every start. If `RivellonRenewed.log` says it cannot write `dgVoodoo.conf`, turn the watermark off yourself in `dgVoodooCpl.exe` (tab *DirectX*, *dgVoodoo Watermark*).

## Settings

All settings are in `RivellonRenewed.ini` in the game folder. Each one is explained by a comment above it, and [Features and settings](features.md) says which settings belong to which feature. Every feature can be switched off on its own (`0` = off, or `original` where the comment says so). Change the file while the game is not running.

## Updating

1. Note your own changes in `RivellonRenewed.ini` – the new zip replaces the file.
2. Unpack the new zip into the game folder and replace all files.
3. **Windows:** run `RivellonRenewed-Setup.cmd` and choose **1** again; it updates dgVoodoo2 if the new version needs it. **Steam Deck:** nothing more to do, the launch options stay.

## Uninstalling

- **Windows:** double-click `RivellonRenewed-Setup.cmd` and choose **2**. It removes the mod, its loader (`winmm.dll`) and the dgVoodoo2 files it installed (nothing it did not put there); the game then runs as the original. Restore your backed-up `winmm.dll` if you had one.
- **Steam Deck:** delete `winmm.dll`, `RivellonRenewed.asi`, `RivellonRenewed.ini`, `RivellonRenewed.log`, `RivellonRenewed.prev.log`, `RivellonRenewed-Setup.cmd` and the folder `RivellonRenewed` from the game folder, and clear the launch options.

The mod never changes your savegames or `config.div`.
