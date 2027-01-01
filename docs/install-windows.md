← [Rivellon Renewed](../README.md) · [Steam Deck](install-steam-deck.md) · [Configuration](configuration.md) · [Help](help.md)

# Installation on Windows

You need Windows 10 or 11 and Divine Divinity **1.0062A**, the version Steam and GOG sell ([other versions](help.md#which-versions-work)). No administrator rights are needed.

## Installing

1. Download `RivellonRenewed-<version>.exe` from [Releases](https://github.com/ermerp/rivellon-renewed/releases) and start it from anywhere, for example from the download folder.
2. It looks for the game by itself (Steam and GOG). If it does not find it, choose the folder with `div.exe`.
3. Choose **Install**.
4. Start the game with **Play**, or as usual through Steam or GOG. The banner "Rivellon Renewed v<version> active" in the top-left corner of the main menu shows that the mod is loaded.

   ![The top-left corner of the main menu: the banner and below it the button Mod settings](images/screens/menu-button.webp)

**Windows warns about an unknown publisher?** The program carries no paid signature, so Windows may show "Windows protected your PC" at its first start. *More info* → *Run anyway* starts it. If you want to be sure that the file is the one from GitHub, compare its SHA-256 with the value in the release: `certutil -hashfile RivellonRenewed-<version>.exe SHA256`.

The program comes with v0.05 and later. It stays in the game folder as `RivellonRenewed.exe`; there you also [change the settings](#changing-settings).

### By hand, from the zip

1. Download `RivellonRenewed-<version>.zip` and unpack all of it into the game folder: in Steam right-click Divine Divinity → *Manage* → *Browse local files*; with GOG it is the folder with `div.exe`.
2. If there already is a `winmm.dll` in that folder (another mod), back it up first – the zip contains its own.
3. Start `RivellonRenewed.exe` there and choose **Install**: it adds dgVoodoo2. `RivellonRenewed-Setup.cmd` with choice **1** does the same in a text window.

## What the installation does

- **First it copies your savegames** into the folder `savegames-backup-v<version>` in the game folder, at every new version ([details](help.md#the-copy-of-your-savegames)). If that fails, nothing is installed until you decide.
- It puts the mod and its loader (`winmm.dll`) into the game folder. A `winmm.dll` of another program is left alone; the program then tells you and changes nothing.
- It adds [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2) 2.87.8, unchanged and checked (SHA-256). It gives the borderless full screen and sharp scaling; without it the mod works too, with the game's own full screen, as far as the game itself still starts on your PC ([more](help.md#known-issues)). Everything is in the download; nothing is loaded from the internet.
- The mod sets dgVoodoo2's options (watermark off, borderless full screen, scaling) at every start. If `RivellonRenewed.log` says it cannot write `dgVoodoo.conf`, turn the watermark off yourself in `dgVoodooCpl.exe` (tab *DirectX*, *dgVoodoo Watermark*).

## Changing settings

In the game's main menu, click **Mod settings** at the top left: the game ends and the program opens. **Play** starts the game again. The button is there until you load or begin a game. Or start `RivellonRenewed.exe` in the game folder. [All settings](configuration.md)

## Updating

- **From the game:** when there is a new version, the main menu has a second button there, **Update to v…**. It ends the game and opens the program; **Update** downloads, checks and installs it.
- **Or** start the program of the new version and choose **Update**.

Your settings and savegames stay. The game asks GitHub for the newest version once per start; `[General] UpdateCheck` [switches that off](configuration.md).

## Uninstalling

If you want to remove the game too, remove the mod first: Steam and GOG delete only the game's own files. Is the game gone already? Then delete its folder yourself; keep `savegames` from it if you want your saves.

Start `RivellonRenewed.exe` in the game folder and choose **Uninstall**. It removes the mod with its settings and logs, its loader and the dgVoodoo2 files it installed (nothing it did not put there); the game then runs as the original. Restore your backed-up `winmm.dll` if you had one. Your savegames stay, and so do the copies of them (folders `savegames-backup-v…`); delete those yourself when you no longer need them.
