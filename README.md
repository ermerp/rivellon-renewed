![Rivellon Renewed](docs/images/banner.png)

[![Latest tag](https://img.shields.io/github/v/tag/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/tags)
[![Release date](https://img.shields.io/github/release-date/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/releases/latest)
[![Commits since latest release](https://img.shields.io/github/commits-since/ermerp/rivellon-renewed/latest?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/commits/main)

# Rivellon Renewed

*A modernization mod that brings Divine Divinity to today's PCs and the Steam Deck* – unofficial, for the Steam/GOG version 1.0062A of the game (Larian Studios, 2002).

Rivellon Renewed is a plugin that loads with the game and changes it in memory only; no game file is modified. It draws the game's texts in sharp vector faces in the game's own look, starts the game in your monitor's resolution without a configuration tool, and fixes a few old annoyances. It works on Windows and on the Steam Deck, and every feature can be switched off in `RivellonRenewed.ini`.

## Features

- Game texts in vector faces in the game's own look: menu (Uncial Antiqua), diary title (Almendra SC), interface (Marcellus SC), books and letters (Fondamento, wider line pitch), dialog (DejaVu Sans Condensed Bold); the same pixels on Windows and Steam Deck.
- The game starts in the monitor's resolution, up to 1080 lines by default (1280×800 on the Steam Deck) – no configuration tool needed; `config.div` stays unchanged.
- Borderless full screen through dgVoodoo2 (Alt+Tab works), dgVoodoo watermark off.
- F10 and a lone Alt no longer freeze the game.
- Key repeat for Backspace, Delete, Left and Right in text fields.
- Smaller walk/run circle (225 px at every resolution) and double click to run.
- Ground fog on, kept in sync with the game's performance page.
- 3D shadows on, so walls block the hero's light circle; kept in sync with the game's performance page.
- The hero sees persons and monsters up to the screen's edge, not only to the edge of an 800×600 screen; his bow reaches what he sees, and his arrows fly faster and aim ahead better with each step of Elven Sight; enemies notice him from farther in proportion, but a sneaking Survivor as in the game; the Wizard swaps places with anyone on screen; the light circle around the hero grows with the screen and with each step of Ranger sight, and no longer goes out at a dungeon's north walls; a click on a far person makes the hero go up to it before the dialog opens; the minimap shows the persons seen on screen, and the shroud lifts as far as the light circle reaches.
- 33 bugs of the game fixed, each with its own switch ([list](docs/fixes.md)):
  - quests that could get stuck or go wrong (Broken Wheel, Merchants Guild, Trevor, Slasher, Corinna, Zaknadrix, Mardaneus, Dr. Elrath, Zombie Jake and more);
  - crashes: after about a hundred loads in one sitting, and when loading or saving a game that goes back to a save of patch 1.33 or 1.34;
  - sight and resistances that changed for good through items with skills, enemies that died without corpse and loot;
  - exploits that created items and gold; movies that ignored the volume and ended on Alt+Tab.
- Optional: intro and story movies fill the screen (`[Display] FullScreenMovies=1`).
- A start banner "Rivellon Renewed v0.02 active" for a few seconds; frame-rate display on Ctrl+Shift+F2.

Each feature with its settings: [docs/features.md](docs/features.md). Changes per version: [CHANGELOG.md](CHANGELOG.md).

## Requirements

- Divine Divinity **1.0062A**, the version Steam sells (German, English and French tested). The GOG version should be the same build but is not tested yet.
- Windows 10/11, or a Steam Deck with Proton.
- The Russian Steam edition (1.0061) is supported on a best-effort basis: overlay and input work, the texts keep the game's original Cyrillic letters.

## Installation on Windows

1. Download `RivellonRenewed-<version>.zip` from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam right-click Divine Divinity → *Manage* → *Browse local files* (the folder with `div.exe`).
3. If there already is a `winmm.dll` in that folder (another mod), back it up – the zip contains its own `winmm.dll`.
4. Unpack the whole zip into the game folder.
5. Double-click `RivellonRenewed-Setup.cmd` and choose **1** (install dgVoodoo2). It downloads [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2) 2.87.6 from its official release, checks it (SHA-256) and puts its files into the game folder. Recommended: it gives the borderless full screen and sharp scaling. Without it the mod works too, with the game's own full screen.
6. Start the game as usual. The banner "Rivellon Renewed v0.02 active" in the top-left corner shows that the mod is loaded.

No administrator rights are needed. The mod sets dgVoodoo2's options (watermark off, borderless full screen, scaling) at every start; if `RivellonRenewed.log` says it cannot write `dgVoodoo.conf`, turn the watermark off yourself in `dgVoodooCpl.exe` (tab *DirectX*, *dgVoodoo Watermark*).

## Installation on the Steam Deck

1. Switch to Desktop Mode and download the zip from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam *Manage* → *Browse local files* (usually `~/.local/share/Steam/steamapps/common/divine_divinity`).
3. Unpack the whole zip into it. There is no setup to run on the Deck: `RivellonRenewed-Setup.cmd` is for Windows only (it installs dgVoodoo2, which the Deck does not need).
4. Still in Desktop Mode, copy this line from this page in the browser and paste it into the game's *Properties* → *Launch Options* (Ctrl+V):
   ```
   WINEDLLOVERRIDES="winmm=n,b" %command%
   ```
5. Switch back to Game Mode and start the game there. On the very first start after installing the game, Steam runs the configuration tool and then the game once **without** the mod (no banner) – quit it from the main menu; Steam then starts the game again by itself, now with the mod.

## Settings

All settings are in `RivellonRenewed.ini` in the game folder; each one is explained by a comment above it, and [docs/features.md](docs/features.md) says which settings belong to which feature. Every feature can be switched off on its own (`0` = off). Change the file while the game is not running.

## Uninstall

- **Windows:** double-click `RivellonRenewed-Setup.cmd` and choose **2**. It removes the mod, its loader (`winmm.dll`) and the dgVoodoo2 files it installed (nothing it did not put there); the game then runs as the original. Restore your backed-up `winmm.dll` if you had one.
- **Steam Deck:** delete `winmm.dll`, `RivellonRenewed.asi`, `RivellonRenewed.ini`, `RivellonRenewed.log`, `RivellonRenewed.prev.log`, `RivellonRenewed-Setup.cmd` and the folder `RivellonRenewed` from the game folder, and clear the launch options.

The mod never changes `config.div` or the savegames you already have. A game you save while it runs keeps the corrected story rules, also after the mod is removed.

## Known issues

- **Make a copy of the folder `savegames` before you install or update.** The bug fixes were tested one by one, but nobody has played through the whole game with all of them yet, so side effects later in the story cannot be ruled out. If something looks wrong, switch the fix off in `[Fixes]` and please report it.
- After starting a new game the world can stay black with "Game paused" in a corner – click once into the game to continue.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- While the frame-rate display is on, it can appear in the preview picture of a save made at that time. The same goes for the start banner if you save within its first seconds.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe` (right-click `div.exe` → *Properties* → *Compatibility*).
- With dgVoodoo2 the Steam overlay does not show.
- A Steam Machine is expected to work like the Steam Deck but is not tested.

## Reporting problems

Please open an [issue](https://github.com/ermerp/rivellon-renewed/issues) and attach the logs from the game folder: `RivellonRenewed.log` (the last start) and `RivellonRenewed.prev.log` (the one before); older starts are in `RivellonRenewed\logs\`. Say whether you play on Windows or the Deck and which language your game is in.

## Thanks

- **Larian Studios** for Divine Divinity.
- What the mod is built on: **ThirteenAG** for [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), which loads the mod; **Dege** for [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2); **Tsuda Kageyu** for [MinHook](https://github.com/TsudaKageyu/minhook) (with the Hacker Disassembler Engine by Vyacheslav Patkov); **Sean Barrett** for [stb_truetype](https://github.com/nothings/stb).
- **vvoland** for the reverse-engineering notes of [OpenDivine](https://github.com/vvoland/opendivine), the source of many leads, and **atom0s** for the developer mode and [divproxy](https://github.com/atom0s/divproxy).
- **[Raanar](https://github.com/Raan)** for his Divine Divinity tools.
- **[Ry.Morrow](https://www.youtube.com/@ry.morrow)** and **[Magilla Grodd](https://www.youtube.com/@magillagrodd)** for their videos on Divine Divinity, which pointed us to problems worth fixing and to the game's patch history.
- **Brian J. Bonislawsky** (Astigmatic) for Uncial Antiqua, Fondamento and Marcellus SC, **Ana Sanfelippo** for Almendra SC, and the **DejaVu fonts team**.

Everyone else who helped – forum posts, wikis, other modders – and everything we use from others, with links: [docs/credits.md](docs/credits.md).

## How this mod is made

Rivellon Renewed is developed with the help of an AI assistant, Claude Code (Anthropic). It does most of the reverse engineering of the game's EXE, writes most of the code and the documentation, and runs automated tests. A human decides what the mod does and how it looks, tries it on Windows and the Steam Deck, and approves every release. The bug fixes of the game were tested by the assistant in automated runs of the real game, not by a human play-through. The game's code is never copied: findings are written down in our own words (`docs/re/`) and the mod is our own code.

## Building (developers)

Requirements: Visual Studio Build Tools 2022 (MSVC, x86), CMake ≥ 3.24.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release
```

Output: `build/Release/RivellonRenewed.asi`. Configuring fetches [MinHook](https://github.com/TsudaKageyu/minhook) v1.3.4 and [stb_truetype](https://github.com/nothings/stb) v1.28 (pinned commits) via CMake `FetchContent`. Unit tests (no game needed): `ctest -C Release --test-dir build --output-on-failure`. Release zip: `tools/release/New-Release.ps1` ([docs/dev/workflow.md](docs/dev/workflow.md)).

What we learned about the game: [docs/how-the-game-works.md](docs/how-the-game-works.md), in detail in [docs/re/](docs/re/README.md). Why the mod is built the way it is: [docs/decisions.md](docs/decisions.md).

## Notice

Not affiliated with or endorsed by Larian Studios. Divine Divinity is a trademark of Larian Studios.

This project contains **no game files** and requires a legally purchased copy of Divine Divinity.

## License

Our own code is under the [MIT License](LICENSE); it does not cover the game, which belongs to Larian Studios. Bundled and downloaded third-party components (MinHook, stb_truetype, Ultimate ASI Loader, the fonts, dgVoodoo2) keep their own licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). The release zip carries the license texts in `RivellonRenewed\licenses\` and `RivellonRenewed\fonts\`.
