← [Rivellon Renewed](../README.md) · [Windows](install-windows.md) · [Configuration](configuration.md) · [Help](help.md)

# Installation on the Steam Deck

You need a Steam Deck with Proton and Divine Divinity **1.0062A**, the version Steam sells ([other versions](help.md#which-versions-work)). A Steam Machine is expected to work like the Steam Deck but is not tested.

## Installing

1. Switch to Desktop Mode and download the zip from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam *Manage* → *Browse local files* (usually `~/.local/share/Steam/steamapps/common/divine_divinity`).
3. Unpack the whole zip into it. There is no setup to run on the Deck: `RivellonRenewed-Setup.cmd` is for Windows only (it installs dgVoodoo2, which the Deck does not need).
4. Still in Desktop Mode, copy this line from this page in the browser and paste it into the game's *Properties* → *Launch Options* (Ctrl+V):
   ```
   WINEDLLOVERRIDES="winmm=n,b" %command%
   ```

   ![The game's properties in Steam with the line in the field Launch Options](images/screens/deck-launch-options.webp)

5. Switch back to Game Mode and start the game there. The banner "Rivellon Renewed v0.04 active" in the top-left corner shows that the mod is loaded.

   ![The start banner in the top-left corner of the game on the Steam Deck](images/screens/deck-banner.webp)

**No banner on the very first start?** After installing the game, Steam first runs the configuration tool and then the game once **without** the mod. Quit it from the main menu; Steam then starts the game again by itself, now with the mod.

**Nothing to be seen at first?** The mod's first start can take longer, once, because it [copies your savegames](versions/v0.03.md#a-copy-of-your-savegames) before the game opens. If you already used v0.03, the copy is there and nothing is copied again. Until then you only see Steam's loading screen; please do not cancel the start.

## Updating

1. Note your own changes in `RivellonRenewed.ini` – the new zip replaces the file.
2. In Desktop Mode, unpack the new zip into the game folder and replace all files. The launch options stay.
3. Start the game in Game Mode. After an update from v0.02 or older the first start copies your savegames once, see [Installing](#installing).

## Uninstalling

1. Delete `winmm.dll`, `RivellonRenewed.asi`, `RivellonRenewed.ini`, `RivellonRenewed.log`, `RivellonRenewed.prev.log`, `RivellonRenewed-Setup.cmd` and the folder `RivellonRenewed` from the game folder.
2. Clear the launch options.

Your savegames stay. So do the copies of them (folders `savegames-backup-v0.04` and, from an earlier version, `savegames-backup-v0.03` in the game folder); keep them, or delete them yourself when you no longer need them.
