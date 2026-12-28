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
- **Fewer bugs** – more than 30 faults of the game corrected: blocked quests, crashes, lost items.

**[Install](#installation)** · **[Configure](docs/configuration.md)** · **[Help](docs/help.md)** · **[All versions](CHANGELOG.md)**

## Latest update: v0.03, bugs fixed

Larian fixed many faults of the game in patches for the CD version, but Steam and GOG sell an edition that lacks many of these fixes. v0.03 brings them back with code of our own, and corrects some faults that no patch ever fixed.

- **Quests and scenes** – quests that could get stuck can be finished, and scenes no longer hang or repeat.
- **Talks and trade** – the right answers at the right time, and Finnigan in the Thieves Guild has goods to sell.
- **Crashes and saves** – many loads in one sitting, and games from the old patches can be saved again.
- **Fights and items** – stunned enemies leave their loot, and items with skills no longer spoil the hero's values.
- **Exploits and movies** – no items out of nothing, and movies follow your volume settings.

![Finnigan's trade window: in the original he has three cheap things, with the mod gold and potions](docs/images/screens/finnigan.webp)

**[The full list of fixes](docs/versions/v0.03.md)**

**Please note:** the AI assistant tested the fixes one by one in automated runs. No human has played through the whole game with them. Corrected story rules stay in your saves, also without the mod; so v0.03 copies your savegames once at its first start. Every fix [can be switched off](docs/configuration.md#bug-fixes).

## Previous updates

- **Sight to the screen's edge** – with bows, enemies and minimap to match, so the balance stays.
- **Light that fits the screen** – a larger light circle that stops at walls.
- **Walk up, then talk** – click on someone far away and the hero goes there first.
- **Sharp text** – new typefaces that match the original, the same on Windows and the Deck.
- **No configuration tool** – the game starts in your monitor's format, borderless on Windows.
- **Double click to run** – and a small walking circle, as at 800×600.

![A busy square by day: in the original the persons near the edges are missing, with the mod everyone is visible](docs/images/screens/sight.webp)

![A village at night: in the original the hero stands in a small spot of light, with the mod the light reaches across the square](docs/images/screens/light.webp)

![A letter from the game: the original's small bitmap letters next to the mod's sharp ones](docs/images/screens/letter.webp)

![A conversation: the original's dialog text next to the mod's](docs/images/screens/dialog.webp)

**Everything about [v0.02](docs/versions/v0.02.md) and [v0.01](docs/versions/v0.01.md)**

## Installation

For Divine Divinity **1.0062A**, the version Steam and GOG sell. [Other versions](docs/help.md#which-versions-work)

| [**Install on Windows →**](docs/install-windows.md) | [**Install on the Steam Deck →**](docs/install-steam-deck.md) |
|:---:|:---:|
| Windows 10 and 11 | SteamOS with Proton |

- **A copy of your savegames:** at the first start the mod copies them once to the folder `savegames-backup-v0.03` in the game folder. [More](docs/versions/v0.03.md#a-copy-of-your-savegames)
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
- **Chordian** for sharing [51 savegames](https://www.nicouzouf.com/en/?id=divinedivinity) from a whole playthrough in 2004. Without them we could not have reproduced and tested many of the quest fixes.
- **Brian J. Bonislawsky** (Astigmatic) for Uncial Antiqua, Fondamento and Marcellus SC, **Ana Sanfelippo** for Almendra SC, and the **DejaVu fonts team**.

Everyone else who helped – forum posts, wikis, other modders – and everything we use from others, with links: [docs/credits.md](docs/credits.md).

## Notice

Not affiliated with or endorsed by Larian Studios. Divine Divinity is a trademark of Larian Studios.

This project contains **no game files** and requires a legally purchased copy of Divine Divinity.

Screenshots show Divine Divinity, © Larian Studios. They are not covered by this project's license.

## License

Our own code is under the [MIT License](LICENSE); it does not cover the game, which belongs to Larian Studios. Bundled and downloaded third-party components keep their own licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
