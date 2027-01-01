← [Rivellon Renewed](../README.md) · [Windows](install-windows.md) · [Steam Deck](install-steam-deck.md) · [Configuration](configuration.md)

# Help

## Which versions work

| Version of the game | State |
|---|---|
| Steam, 1.0062A | supported; German, English and French tested |
| GOG, 1.0062A | supported since v0.04, which also knows GOG's `div.exe`; the English edition was tested on Windows, and on the Steam Deck with GOG's files. German and French are not tested |
| GOG, Russian edition, 1.0062A | works since v0.04 without changing a setting: the texts keep the game's original Cyrillic letters. Tested on the Steam Deck with GOG's files, not yet on Windows |
| Korean fan translation by AstroAnchovy, with 1.0062A | works since v0.04 without changing a setting: the texts keep the translation's letters, in the game's original colors. Tested with version 1.2 of the translation |
| Russian Steam edition, 1.0061 | best effort: overlay and input work, the texts keep the game's original Cyrillic letters. The corrected quests and dialogs work. The logo movie fills the screen since v0.05 (the others were not tried). Most of the rest does nothing there, because the program is built differently: the larger sight and light, and nearly all fixes of skills, frost weapons, exploits and crashes |

## Known issues

- In the Russian Steam edition 1.0061 the world can stay black after starting a new game, with "Game paused" in a corner – click once into the game to continue. In 1.0062A [v0.04 has fixed it](versions/v0.04.md#no-more-black-world-at-a-new-game).
- On the Steam Deck the world can look black after you opened the Steam menu with Shift+Tab on a keyboard while the pointer was in a corner of the screen. Press Shift once. The game scrolls away from the hero as long as it takes Shift for held down; it does the same without the mod.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- While the frame-rate display is on, it can appear in the preview picture of a save made at that time. The same goes for the start banner with `[Overlay] Status=always`.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe` (right-click `div.exe` → *Properties* → *Compatibility*).
- With dgVoodoo2 the Steam overlay does not show.
- **The game closes right after the start without dgVoodoo2**, for example after uninstalling the mod: some monitors and drivers no longer offer the 16-bit picture modes the original needs. Right-click `div.exe` → *Properties* → *Compatibility* → *Reduced color mode* → *16-bit (65536) color* may help, or install the mod with dgVoodoo2 again.
- After the scene in the vampire's cave the bats can kill the hero, who then has almost no health left (the game does the same without the mod). [What helps](versions/v0.03.md#quests-and-story)
- Frost weapons do not freeze with every blow any more, and a thawed enemy is safe from them for a while; the game does not show this. That is meant so. [The rule, and how to switch it off](versions/v0.04.md#frost-weapons-need-luck)
- Friendly persons sometimes turn hostile and attack the hero for no visible reason. Players report it from the game without the mod; we could not reproduce it, and the cause is unknown. If it happens to somebody the main quest needs, the quest can get stuck. Keep several saves, and go back to one from before it happened. Such a save would help us find the cause: [Reporting problems](#reporting-problems).
- Finnigan in the Thieves Guild does not trade with a hero he dislikes: his window stays empty. [Why](versions/v0.03.md#quests-and-story)

## Common questions

**How do I see that the mod is running?**
The banner "Rivellon Renewed v0.05 active" shows in the top-left corner of the main menu until you load or begin a game.

**Where do I change the settings?**
In the game's main menu: **Mod settings** at the top left. It is there until you load or begin a game. Is there no button? Then start `RivellonRenewed.exe` in the game folder. [Configuration](configuration.md)

**There is no banner on the Steam Deck.**
Check the launch options from the [installation steps](install-steam-deck.md#installing). The very first start after installing the game always runs without the mod.

**Figures and texts are too small.**
The game does not scale its picture: a higher resolution shows more of the world with smaller figures. Set a smaller size with [`[Display] Resolution`](configuration.md#picture-and-movies).

**Can I use my old saves?**
Yes, also saves made with the old patches 1.33 and 1.34. The mod does not change a save by loading it. But corrected story rules are written into the next save you make and stay there, also without the mod. That is why your savegames are [copied](#the-copy-of-your-savegames) before the mod is installed or updated.

**Can I remove the mod again?**
Yes, at any time: [Windows](install-windows.md#uninstalling), [Steam Deck](install-steam-deck.md#uninstalling). The mod never changes the game's `config.div`.

**Were the bug fixes tested?**
Each one on its own, by the AI assistant in automated runs, not by a human playing through the game. [More](versions/v0.03.md#before-you-play)

**I want one thing back as it was.**
Every feature has its own switch: [Configuration](configuration.md).

**The program says that `RivellonRenewed.ini` cannot be read.**
Another program has the file open, or an editor saved it in an encoding the program cannot convert without losing letters. Nothing was changed. Close the other program, or save the file in the editor as UTF-8, and choose **Try again**. Without the file the mod is installed with its default settings.

**An update changed my settings.**
The settings from before the last update are in `RivellonRenewed.ini.old` in the game folder.

## The copy of your savegames

**Where is it, and how do I put it back?**
In the game folder, beside `savegames`: folders named `savegames-backup-v<version>`.

- `RivellonRenewed.exe` makes one before every installation and update, named after the version it installs. Further copies for the same version end in `-2`, `-3`; the highest number is the newest.
- If you unpack the zip by hand, the mod makes one itself, once, at its first start: `savegames-backup-v0.04`. It does not if there is a copy of v0.04 or later already.

If you have used the mod since before v0.05, newer copies can already hold corrected story rules. The oldest copy is the closest to the original game.

A copy may lack older saves: it holds [2 GB at most](versions/v0.04.md#a-copy-of-your-savegames), the newest saves first. Then a text file `not-copied.txt` in it names the others. They are still in `savegames`. **So do not delete `savegames`, and put back only the saves you want:**

1. Quit the game.
2. If you want to go on without the corrected story rules, switch the [fixes](configuration.md#bug-fixes) for quests and story off, or uninstall the mod. Otherwise the rules get into your next save again.
3. Make a copy of the whole folder `savegames` under another name, for example `savegames-old`. It keeps everything you have now.
4. Each save is a folder with the name you gave it. In `savegames`, delete the folder of the save you want back.
5. Copy the folder of the same name from the copy into `savegames`.

Saves you did not touch stay where they are, also those that are not in the copy.

**The copy lacks saves, and I want a complete one.**
Quit the game and copy the folder `savegames` by hand. To have later copies complete too, set `[General] SaveBackupMaxMB=0`. Saves you have saved over with the mod since then hold its story rules already.

**May I delete it?**
Yes, when you no longer need it. But as long as you use the mod, leave the folder of the newest version in place, even if you empty it: without any copy of v0.04 or later the mod makes a new one at the next start. All others can go completely.

**The game says "Your savegames could not be copied".**
The game runs all the same. Quit it before you load or save, and copy the folder `savegames` by hand. The note names the reason, and `RivellonRenewed.log` says more:

- *not enough free disk space*: free some space, or lower the limit of the copy, [`[General] SaveBackupMaxMB`](configuration.md#savegame-copy-logs-and-test-aids).
- *no access to the folder*: the game folder is write-protected.
- *a file is in use* or *a file changed meanwhile*: close the program that uses it, for example a cloud sync.
- *another folder is in the way*: move the folder `savegames-backup-v…-incomplete` out of the game folder.
- *it contains a link*: the mod does not follow links to other folders. Keep your own copy and set [`[General] SaveBackup`](configuration.md#savegame-copy-logs-and-test-aids) to `0`.

The mod tries again at every start. A copy made later holds the saves as they are then.

## Reporting problems

Please open an [issue](https://github.com/ermerp/rivellon-renewed/issues) and attach the logs from the game folder:

- `RivellonRenewed.log` – the last start
- `RivellonRenewed.prev.log` – the one before
- `RivellonRenewed\logs\` – older starts

Say whether you play on Windows or the Deck and which language your game is in.
