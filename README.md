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
- **Fewer bugs** – more than 70 faults of the game corrected: blocked quests, hanging scenes, crashes, skills that did not work. [The whole list](docs/fixed-bugs.md)

**[Install](#installation)** · **[Configure](docs/configuration.md)** · **[Fixed bugs](docs/fixed-bugs.md)** · **[Help](docs/help.md)** · **[All versions](CHANGELOG.md)**

## Latest update: v0.04, quests, skills and fair fights

Quests that broke because you did things in the wrong order, skills that never did what they promise, and frost weapons that won every fight: v0.04 corrects about as many faults as v0.03 did.

- **Quests in any order** – in more than a dozen quests, doing something too early or too late, or closing a talk too soon, no longer costs you the quest or its reward.
- **Scenes that end** – no more waiting for somebody who is dead, with the controls gone and saving blocked.
- **Skills keep their promise** – True Shot, Crossbow Expertise, Lightning Damage and five more now work as their text says.
- **Frost needs luck** – a frost weapon no longer freezes with every blow. Better frost works more often and longer, and even bosses hit back now.
- **Loyal creatures** – your summoned creatures no longer attack you when you walk about as a ghost.
- **Easier to install on Windows** – dgVoodoo2 comes with the mod, and the picture stays sharp on laptops with display scaling.

![The statue of the holy weapons: in the original it stays silent once a tomb was opened too early, with the mod it lets you choose the weapon you keep](docs/images/screens/holy-weapons.webp)

**[Everything about v0.04](docs/versions/v0.04.md)** · **[All fixed bugs](docs/fixed-bugs.md)**

**Please note:** the AI assistant tested the fixes one by one in automated runs. No human has played through the whole game with them. Corrected story rules stay in your saves, also without the mod; so the mod copies your savegames once at its first start. Every fix [can be switched off](docs/fixed-bugs.md#switching-a-fix-off).

## Previous updates

- **The first 36 bugs fixed** – blocked quests, hanging scenes, lost loot, exploits, and crashes when loading and saving.
- **Sight to the screen's edge** – with bows, enemies and minimap to match, so the balance stays.
- **Light that fits the screen** – a larger light circle that stops at walls.
- **Walk up, then talk** – click on someone far away and the hero goes there first.
- **Sharp text** – new typefaces that match the original, the same on Windows and the Deck.
- **No configuration tool** – the game starts in your monitor's format, borderless on Windows.
- **Double click to run** – and a small walking circle, as at 800×600.

![Finnigan's trade window: in the original he has three cheap things, with the mod gold and potions](docs/images/screens/finnigan.webp)

![A busy square by day: in the original the persons near the edges are missing, with the mod everyone is visible](docs/images/screens/sight.webp)

![A village at night: in the original the hero stands in a small spot of light, with the mod the light reaches across the square](docs/images/screens/light.webp)

![A letter from the game: the original's small bitmap letters next to the mod's sharp ones](docs/images/screens/letter.webp)

![A conversation: the original's dialog text next to the mod's](docs/images/screens/dialog.webp)

**Everything about [v0.03](docs/versions/v0.03.md), [v0.02](docs/versions/v0.02.md) and [v0.01](docs/versions/v0.01.md)**

## Installation

For Divine Divinity **1.0062A**, the version Steam and GOG sell. [Other versions](docs/help.md#which-versions-work)

| [**Install on Windows →**](docs/install-windows.md) | [**Install on the Steam Deck →**](docs/install-steam-deck.md) |
|:---:|:---:|
| Windows 10 and 11 | SteamOS with Proton |

- **A copy of your savegames:** at the first start the mod copies them once to the folder `savegames-backup-v0.04` in the game folder, up to 2 GB, the newest first. [More](docs/versions/v0.04.md#a-copy-of-your-savegames)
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

Our own code is under the [MIT License](LICENSE); it does not cover the game, which belongs to Larian Studios. Bundled third-party components keep their own licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
