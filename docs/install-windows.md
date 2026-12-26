← [Rivellon Renewed](../README.md) · [Steam Deck](install-steam-deck.md) · [Configuration](configuration.md) · [Help](help.md)

# Installation on Windows

You need Windows 10 or 11 and Divine Divinity **1.0062A**, the version Steam and GOG sell ([other versions](help.md#which-versions-work)). No administrator rights are needed.

## Installing

1. Download `RivellonRenewed-<version>.zip` from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam right-click Divine Divinity → *Manage* → *Browse local files*; with GOG it is the folder you installed the game into (the one with `div.exe`).
3. If there already is a `winmm.dll` in that folder (another mod), back it up – the zip contains its own `winmm.dll`.
4. Unpack the whole zip into the game folder.

5. Double-click `RivellonRenewed-Setup.cmd` and choose **1** (install dgVoodoo2). Recommended: it gives the borderless full screen and sharp scaling.

6. Start the game as usual. The banner "Rivellon Renewed v0.03 active" in the top-left corner shows that the mod is loaded.

   ![The start banner in the top-left corner of the game](images/screens/windows-banner.webp)

**Nothing to be seen at first?** The first start with v0.03 can take longer, once, because the mod [copies your savegames](versions/v0.03.md#a-copy-of-your-savegames) before the game opens. Until then nothing is to be seen; please do not end the game.

**Black world after starting a new game?** Click once into the game. More: [known issues](help.md#known-issues).

## What the setup does

- It puts the files of [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2) into the game folder, after checking them (SHA-256). Up to v0.03 it downloads dgVoodoo2 2.87.6 from its official release; from v0.04 on version 2.87.8 is in the zip (folder `RivellonRenewed\dgvoodoo2`) and no internet connection is needed.
- Without dgVoodoo2 the mod works too, with the game's own full screen.
- The mod sets dgVoodoo2's options (watermark off, borderless full screen, scaling) at every start. If `RivellonRenewed.log` says it cannot write `dgVoodoo.conf`, turn the watermark off yourself in `dgVoodooCpl.exe` (tab *DirectX*, *dgVoodoo Watermark*).

## Updating

1. Note your own changes in `RivellonRenewed.ini` – the new zip replaces the file.
2. Unpack the new zip into the game folder and replace all files.
3. Run `RivellonRenewed-Setup.cmd` and choose **1** again; it updates dgVoodoo2 if the new version needs it.
4. Start the game. The first start after an update to v0.03 copies your savegames once, see [Installing](#installing).

## Uninstalling

Double-click `RivellonRenewed-Setup.cmd` and choose **2**. It removes the mod, its loader (`winmm.dll`) and the dgVoodoo2 files it installed (nothing it did not put there); the game then runs as the original. Restore your backed-up `winmm.dll` if you had one. Your savegames stay, and so does the copy of them (folder `savegames-backup-v0.03`); delete that yourself when you no longer need it.
