← [Rivellon Renewed](../README.md) · [Windows](install-windows.md) · [Configuration](configuration.md) · [Help](help.md)

# Installation on the Steam Deck

You need a Steam Deck with Proton and Divine Divinity **1.0062A**, the version Steam sells ([other versions](help.md#which-versions-work)). A Steam Machine is expected to work like the Steam Deck but is not tested.

## Installing

1. Switch to Desktop Mode and download `RivellonRenewed-<version>.zip` from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam *Manage* → *Browse local files* (usually `~/.local/share/Steam/steamapps/common/divine_divinity`).
3. Unpack the whole zip into it. There is nothing to install after that: dgVoodoo2, which `RivellonRenewed-Setup.cmd` adds, is for Windows only.
4. Still in Desktop Mode, copy this line from this page in the browser and paste it into the game's *Properties* → *Launch Options* (Ctrl+V):
   ```
   WINEDLLOVERRIDES="winmm=n,b" %command%
   ```

   ![The game's properties in Steam with the line in the field Launch Options](images/screens/deck-launch-options.webp)

5. Switch back to Game Mode and start the game there. The banner "Rivellon Renewed v<version> active" in the top-left corner of the main menu shows that the mod is loaded.

   ![The top-left corner of the main menu: the banner and below it the button Mod settings](images/screens/menu-button.webp)

**No banner on the very first start?** After installing the game, Steam first runs the configuration tool and then the game once **without** the mod. Quit it from the main menu; Steam then starts the game again by itself, now with the mod.

**Nothing to be seen at first?** The first start with the mod can take longer, once, because it [copies your savegames](help.md#the-copy-of-your-savegames) before the game opens. It does so too if you come from v0.03 or older; a copy made since v0.04 is kept, and no new one is made. Until then you only see Steam's loading screen; please do not cancel the start.

## Changing settings

In the game's main menu, tap or click **Mod settings** at the top left: the game ends and the mod's program opens in its place, without leaving Game Mode. **Play** starts the game again. The buttons are there until you load or begin a game.

## Updating

In Game Mode, from v0.05 on: when there is a new version, the game's main menu has a button **Update to v…** at the top left. Tap or click on it: the game ends and the mod's program opens in its place. **Update** downloads, checks and installs it, after copying your savegames; **Play** starts the game again. Your settings and the launch options stay.

From an older version, or by hand: note your own changes in `RivellonRenewed.ini`, unpack the new zip into the game folder in Desktop Mode and replace all files. Then enter your changes in the new `RivellonRenewed.ini` again.

## Uninstalling

If you want to remove the game too, remove the mod first: Steam deletes only the game's own files. Is the game gone already? Then delete its folder yourself; keep `savegames` from it if you want your saves.

1. Delete `winmm.dll`, `RivellonRenewed.exe`, `RivellonRenewed.asi`, `RivellonRenewed.ini`, `RivellonRenewed.ini.old` (if there), `RivellonRenewed.log`, `RivellonRenewed.prev.log`, `RivellonRenewed-Setup.cmd` and the folder `RivellonRenewed` from the game folder.
2. Clear the launch options.

Your savegames stay. So do the copies of them (folders `savegames-backup-v…` in the game folder); keep them, or delete them yourself when you no longer need them.
