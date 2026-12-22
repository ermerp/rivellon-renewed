![Rivellon Renewed](docs/images/banner.png)

[![Latest tag](https://img.shields.io/github/v/tag/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/tags)
[![Release date](https://img.shields.io/github/release-date/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/releases/latest)
[![Commits since latest release](https://img.shields.io/github/commits-since/ermerp/rivellon-renewed/latest?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/commits/main)

# Rivellon Renewed

**A mod that brings Divine Divinity to today's PCs and the Steam Deck.** Unofficial and free, for the Steam version 1.0062A of the game (Larian Studios, 2002). You need your own copy of the game.

Divine Divinity was made for 800×600 screens. On a modern monitor its letters are tiny, people vanish in the middle of the screen, and the hero's light shrinks to a small spot. Rivellon Renewed fixes this and keeps the look of the original. It changes the game in memory only, no game file is modified, and every feature can be switched off.

**[Installation](#installation)** · [All features](docs/features.md) · [Help](docs/help.md) · [What changed](CHANGELOG.md)

## Features

### See the whole screen

The hero [sees persons and monsters](docs/features.md#the-hero-sees-to-the-screens-edge) up to the edge of the screen, and walls still hide what is behind them. The minimap shows the persons you see on screen.

His light circle grows with the screen, and so does the area he uncovers while exploring. The light no longer goes out at a dungeon's north walls. The mod also switches on the game's [3D shadows](docs/features.md#3d-shadows), so walls block the light.

Fighting and skills follow the larger view:

- His bow reaches what he sees. To keep the balance, enemies notice him from farther away in the same proportion. A sneaking Survivor is seen only as far as in the original.
- With each step of Elven Sight his arrows fly faster and aim ahead better. Ranger sight widens his light circle.
- The Wizard can swap places with anyone on screen.

### Read without squinting

Menus, dialogs, books and letters are drawn with [sharp new letters](docs/features.md#text-in-vector-faces), each in a typeface chosen to match the original. The layout stays the game's own, and books and letters get a little more space between the lines.

### Start and play

- **No configuration tool:** the game starts in your [monitor's format](docs/features.md#resolution-without-a-configuration-tool), up to 1080 lines by default. A higher resolution can be set.
- **Borderless full screen** on Windows, with quick Alt+Tab, through [dgVoodoo2](docs/features.md#borderless-full-screen-windows-dgvoodoo2).
- **Walking and running:** a [double click](docs/features.md#walking-and-running-with-the-mouse) makes the hero run. The circle around him in which he only walks is small again.
- **Talking:** click on someone far away and the hero goes there before the talk begins.
- **Typing:** Backspace, Delete, Left and Right [repeat while held](docs/features.md#key-repeat-in-text-fields), for example in the name of a save.
- **No more freezing** when you press [F10 or Alt](docs/features.md#f10-and-alt-no-longer-freeze-the-game).
- **Ground fog**, which Steam ships switched off, [is on](docs/features.md#ground-fog).
- **Optional:** the intro and story movies [fill the screen](docs/features.md#full-screen-movies).
- **Frame rate** on [Ctrl+Shift+F2](docs/features.md#start-banner-and-frame-rate).

### On the Steam Deck

The mod runs in Game Mode at the Deck's full 1280×800, with exactly the same letters as on Windows. Only the borderless full screen is a Windows feature; the Deck does not need it.

[All features in detail, with their settings](docs/features.md)

## Installation

You need Divine Divinity **1.0062A**, the version Steam sells, on Windows 10/11 or on a Steam Deck with Proton. German, English and French are tested. For the GOG version and the Russian edition see [which versions work](docs/install.md#which-versions-work).

### Windows

1. Download `RivellonRenewed-<version>.zip` from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam right-click Divine Divinity → *Manage* → *Browse local files* (the folder with `div.exe`).
3. If there already is a `winmm.dll` in that folder (another mod), back it up – the zip contains its own `winmm.dll`.
4. Unpack the whole zip into the game folder.
5. Double-click `RivellonRenewed-Setup.cmd` and choose **1** (install dgVoodoo2). Recommended: it gives the borderless full screen and sharp scaling. [What the setup does](docs/install.md#what-the-windows-setup-does)
6. Start the game as usual. The banner "Rivellon Renewed v0.02 active" in the top-left corner shows that the mod is loaded.

### Steam Deck

1. Switch to Desktop Mode and download the zip from [Releases](https://github.com/ermerp/rivellon-renewed/releases).
2. Open the game folder: in Steam *Manage* → *Browse local files* (usually `~/.local/share/Steam/steamapps/common/divine_divinity`).
3. Unpack the whole zip into it. There is no setup to run: `RivellonRenewed-Setup.cmd` is for Windows only.
4. Still in Desktop Mode, copy this line from this page in the browser and paste it into the game's *Properties* → *Launch Options* (Ctrl+V):
   ```
   WINEDLLOVERRIDES="winmm=n,b" %command%
   ```
5. Switch back to Game Mode and start the game there. On the very first start after installing the game, Steam runs the configuration tool and then the game once **without** the mod (no banner) – quit it from the main menu; Steam then starts the game again by itself, now with the mod.

### After the installation

- **Black world after starting a new game?** Click once into the game. More under [known issues](docs/help.md#known-issues).
- **Settings:** all are in `RivellonRenewed.ini` in the game folder. [How to change them](docs/install.md#settings)
- **Update or uninstall:** [updating](docs/install.md#updating), [uninstalling](docs/install.md#uninstalling).
- **Something is wrong?** Please open an [issue](https://github.com/ermerp/rivellon-renewed/issues); [what to attach](docs/help.md#reporting-problems).

## How this mod is made

Rivellon Renewed is developed with the help of an AI assistant, Claude Code (Anthropic). It does most of the reverse engineering of the game's EXE, writes most of the code and the documentation, and runs automated tests. A human oversees the process, decides what the mod does and how it looks, and approves every release. The mod is our own code; the game's code is never copied.

[How we work, the rules and the tests](docs/how-it-is-made.md) · [What we learned about the game](docs/how-the-game-works.md) · [All documentation](docs/README.md)

## Thanks

- **Larian Studios** for Divine Divinity.
- What the mod is built on: **ThirteenAG** for [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), which loads the mod; **Dege** for [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2); **Tsuda Kageyu** for [MinHook](https://github.com/TsudaKageyu/minhook) (with the Hacker Disassembler Engine by Vyacheslav Patkov); **Sean Barrett** for [stb_truetype](https://github.com/nothings/stb).
- **vvoland** for the reverse-engineering notes of [OpenDivine](https://github.com/vvoland/opendivine), the source of many leads, and **atom0s** for the developer mode and [divproxy](https://github.com/atom0s/divproxy).
- **[Raanar](https://github.com/Raan)** for his Divine Divinity tools.
- **[Ry.Morrow](https://www.youtube.com/@ry.morrow)** and **[Magilla Grodd](https://www.youtube.com/@magillagrodd)** for their videos on Divine Divinity, which pointed us to problems worth fixing and to the game's patch history.
- **Brian J. Bonislawsky** (Astigmatic) for Uncial Antiqua, Fondamento and Marcellus SC, **Ana Sanfelippo** for Almendra SC, and the **DejaVu fonts team**.

Everyone else who helped – forum posts, wikis, other modders – and everything we use from others, with links: [docs/credits.md](docs/credits.md).

## Notice

Not affiliated with or endorsed by Larian Studios. Divine Divinity is a trademark of Larian Studios.

This project contains **no game files** and requires a legally purchased copy of Divine Divinity.

## License

Our own code is under the [MIT License](LICENSE); it does not cover the game, which belongs to Larian Studios. Bundled and downloaded third-party components keep their own licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
