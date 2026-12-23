![Rivellon Renewed](docs/images/banner.png)

[![Latest tag](https://img.shields.io/github/v/tag/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/tags)
[![Release date](https://img.shields.io/github/release-date/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/releases/latest)
[![Commits since latest release](https://img.shields.io/github/commits-since/ermerp/rivellon-renewed/latest?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/commits/main)

# Rivellon Renewed

**A mod that brings Divine Divinity to today's PCs and the Steam Deck.** Unofficial and free; you need your own copy of the game. No game file is modified, and every feature can be switched off.

- **See the whole screen** – people and monsters no longer vanish in the middle of the picture; the hero sees, shoots and lights his way up to its edge.
- **Read without squinting** – menus, dialogs, books and letters in sharp typefaces that match the original.
- **Start and play** – your monitor's format, borderless full screen and quick Alt+Tab, without a configuration tool.
- **At home on the Steam Deck** – full 1280×800 in Game Mode.

**[Install](#installation)** · **[Configure](docs/configuration.md)** · **[Help](docs/help.md)** · **[All versions](CHANGELOG.md)**

## New in v0.02: see the whole screen

- **Sight to the screen's edge** – nobody vanishes in the middle of the screen any more.
- **Light that fits the screen** – the hero's light circle grows with your resolution and with Ranger sight.
- **Light stops at walls** – the game's 3D shadows are switched on.
- **No sudden darkness** – the light stays on at a dungeon's north walls.
- **More land uncovered** – the black shroud lifts as far as the light reaches.
- **Bows with reach** – the hero shoots as far as he sees.
- **Swifter arrows** – each step of Elven Sight makes them faster and better at hitting walking targets.
- **Watchful enemies** – they notice the hero from farther away too, so the balance stays.
- **Walk up, then talk** – click on someone far away and the hero goes there first.
- **A fuller minimap** – it marks the persons you see on screen.
- **Swap across the screen** – the Wizard trades places with anyone in view.

![A busy square by day: in the original the persons near the edges are missing, with the mod everyone is visible](docs/images/screens/sight.webp)

![A village at night: in the original the hero stands in a small spot of light, with the mod the light reaches across the square](docs/images/screens/light.webp)

**[Everything about v0.02](docs/versions/v0.02.md)**

## Highlights from v0.01

- **Sharp text** – menus, dialogs, books and letters in new typefaces that match the original.
- **Made for the Steam Deck** – full 1280×800 in Game Mode, the same letters as on Windows.
- **No configuration tool** – the game starts in your monitor's format.
- **Borderless full screen** – quick Alt+Tab on Windows.
- **Double click to run** – and a small walking circle, as at 800×600.
- **No more freezing** – F10 and Alt no longer stop the game.
- **Keys that repeat** – hold Backspace to clear the name of a save.
- **Ground fog** – back on, Steam ships it switched off.
- **Movies on the full screen** – optional.

![A letter from the game: the original's small bitmap letters next to the mod's sharp ones](docs/images/screens/letter.webp)

![A conversation: the original's dialog text next to the mod's](docs/images/screens/dialog.webp)

**[Everything about v0.01](docs/versions/v0.01.md)**

## Installation

For Divine Divinity **1.0062A**, the version Steam and GOG sell. [Other versions](docs/help.md#which-versions-work)

| [**Install on Windows →**](docs/install-windows.md) | [**Install on the Steam Deck →**](docs/install-steam-deck.md) |
|:---:|:---:|
| Windows 10 and 11 | SteamOS with Proton |

- **Configuration:** [switch every single feature on or off](docs/configuration.md)
- **Help:** [known issues, common questions, reporting problems](docs/help.md)

## How this mod is made

Rivellon Renewed is developed with the help of an AI assistant, Claude Code (Anthropic). It does most of the reverse engineering of the game's EXE, writes most of the code and the documentation, and runs automated tests. A human oversees the process, decides what the mod does and how it looks, and approves every release. The mod is our own code; the game's code is never copied.

[How we work, the rules and the tests](docs/how-it-is-made.md) · [What we learned about the game](docs/how-the-game-works.md) · [All documentation](docs/README.md)

## Thanks

- **Larian Studios** for Divine Divinity.
- What the mod is built on: **ThirteenAG** for [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), which loads the mod; **Dege** for [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2); **Tsuda Kageyu** for [MinHook](https://github.com/TsudaKageyu/minhook) (with the Hacker Disassembler Engine by Vyacheslav Patkov); **Sean Barrett** for [stb_truetype](https://github.com/nothings/stb).
- **[vvoland](https://github.com/vvoland)** for the reverse-engineering notes of [OpenDivine](https://github.com/vvoland/opendivine), the source of many leads, and **atom0s** for the developer mode and [divproxy](https://github.com/atom0s/divproxy).
- **[Raanar](https://github.com/Raan)** for his Divine Divinity tools.
- **[Ry.Morrow](https://www.youtube.com/@ry.morrow)** and **[Magilla Grodd](https://www.youtube.com/@magillagrodd)** for their videos on Divine Divinity, which pointed us to problems worth fixing and to the game's patch history.
- **Brian J. Bonislawsky** (Astigmatic) for Uncial Antiqua, Fondamento and Marcellus SC, **Ana Sanfelippo** for Almendra SC, and the **DejaVu fonts team**.

Everyone else who helped – forum posts, wikis, other modders – and everything we use from others, with links: [docs/credits.md](docs/credits.md).

## Notice

Not affiliated with or endorsed by Larian Studios. Divine Divinity is a trademark of Larian Studios.

This project contains **no game files** and requires a legally purchased copy of Divine Divinity.

Screenshots show Divine Divinity, © Larian Studios. They are not covered by this project's license.

## License

Our own code is under the [MIT License](LICENSE); it does not cover the game, which belongs to Larian Studios. Bundled and downloaded third-party components keep their own licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
