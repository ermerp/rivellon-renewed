← [Rivellon Renewed](../README.md) · [Steam Deck](install-steam-deck.md) · [Configuration](configuration.md) · [Help](help.md)

# Installation on Windows

You need Windows 10 or 11 and Divine Divinity **1.0062A**, the version Steam and GOG sell ([other versions](help.md#which-versions-work)). No administrator rights are needed.

## Installing

1. Download `RivellonRenewed-<version>.zip` from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam right-click Divine Divinity → *Manage* → *Browse local files*; with GOG it is the folder you installed the game into (the one with `div.exe`).
3. If there already is a `winmm.dll` in that folder (another mod), back it up – the zip contains its own `winmm.dll`.
4. Unpack the whole zip into the game folder.

5. Double-click `RivellonRenewed-Setup.cmd` and choose **1** (install dgVoodoo2). Recommended: it gives the borderless full screen and sharp scaling.

6. Start the game as usual. The banner "Rivellon Renewed v0.02 active" in the top-left corner shows that the mod is loaded.

   ![The start banner in the top-left corner of the game](images/screens/windows-banner.webp)

**Black world after starting a new game?** Click once into the game. More: [known issues](help.md#known-issues).

## What the setup does

- It downloads [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2) 2.87.6 from its official release, checks it (SHA-256) and puts its files into the game folder.
- Without dgVoodoo2 the mod works too, with the game's own full screen.
- The mod sets dgVoodoo2's options (watermark off, borderless full screen, scaling) at every start. If `RivellonRenewed.log` says it cannot write `dgVoodoo.conf`, turn the watermark off yourself in `dgVoodooCpl.exe` (tab *DirectX*, *dgVoodoo Watermark*).

## Updating

1. Note your own changes in `RivellonRenewed.ini` – the new zip replaces the file.
2. Unpack the new zip into the game folder and replace all files.
3. Run `RivellonRenewed-Setup.cmd` and choose **1** again; it updates dgVoodoo2 if the new version needs it.

## Uninstalling

Double-click `RivellonRenewed-Setup.cmd` and choose **2**. It removes the mod, its loader (`winmm.dll`) and the dgVoodoo2 files it installed (nothing it did not put there); the game then runs as the original. Restore your backed-up `winmm.dll` if you had one. Your savegames stay, and so does the copy the mod makes of them from v0.03 on (folder `savegames-backup-v…`); delete that yourself when you no longer need it.
