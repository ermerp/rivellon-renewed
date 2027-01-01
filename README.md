![Rivellon Renewed](docs/images/banner.png)

[![Latest tag](https://img.shields.io/github/v/tag/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/tags)
[![Release date](https://img.shields.io/github/release-date/ermerp/rivellon-renewed?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/releases/latest)
[![Commits since latest release](https://img.shields.io/github/commits-since/ermerp/rivellon-renewed/latest?labelColor=2b2b2b&color=8a7f5f)](https://github.com/ermerp/rivellon-renewed/commits/main)

# Rivellon Renewed

**A mod that brings Divine Divinity to today's PCs and the Steam Deck.** Larian's first Divinity from 2002, as you remember it, only without the small picture, the tiny letters and the quests that break. Free and unofficial; you need your own copy of the game.

- **See the whole screen** – people and monsters no longer vanish in the middle of the picture.
- **Read without squinting** – sharp letters in the style of the original.
- **Fewer bugs** – more than 70 faults of the game corrected.
- **Start and play** – your monitor's format and borderless full screen, without a configuration tool.
- **At home on the Steam Deck** – full 1280×800 in Game Mode.

The mod changes none of the game's files, and every feature can be switched off.

| [**Install on Windows →**](docs/install-windows.md) | [**Install on the Steam Deck →**](docs/install-steam-deck.md) |
|:---:|:---:|
| Windows 10 and 11 | SteamOS with Proton |

For Divine Divinity **1.0062A**, the version Steam and GOG sell ([other versions](docs/help.md#which-versions-work)).

**[Settings](docs/configuration.md)** · **[Fixed bugs](docs/fixed-bugs.md)** · **[Help](docs/help.md)** · **[All versions](CHANGELOG.md)**

## New in v0.05: one program for everything

![The settings page of the program: every setting shows a picture of the original and one with the mod](docs/images/screens/program.webp)

- **Install with one file** – it finds the game, installs the mod and removes it again if you want.
- **Settings with pictures** – see how the original looks and what the mod does, then choose. In English, German and French, with mouse, keyboard or controller.
- **Opens from the game** – the button "Mod settings" in the main menu takes you there, also on the Steam Deck in Game Mode. A second button appears when there is a new version; your saves are copied before the update.
- **Movies fill the screen** – intro and story scenes as large as your screen, undistorted.
- **Alt+Tab that works** – no flicker, no crash in exclusive full screen, no "not responding" while the game loads.

**[Everything about v0.05](docs/versions/v0.05.md)**

## What the mod does

### The world up to the edge of the screen

On a large screen the original shows people and monsters only in the middle. With the mod the hero sees, shoots and lights his way up to the edge. Enemies notice him from farther away too, so the balance stays.

![A busy square by day: in the original the persons near the edges are missing, with the mod everyone is visible](docs/images/screens/sight.webp)

![A village at night: in the original the hero stands in a small spot of light, with the mod the light reaches across the square](docs/images/screens/light.webp)

### Letters you can read

Menus, dialogs, books and letters in new typefaces that match the original, the same on Windows and the Deck.

![A letter from the game: the original's small bitmap letters next to the mod's sharp ones](docs/images/screens/letter.webp)

![A conversation: the original's dialog text next to the mod's](docs/images/screens/dialog.webp)

### Quests, skills and fights that work

- **Quests in any order** – in more than a dozen quests, doing something too early or too late no longer costs you the quest or its reward.
- **Scenes that end** – no more waiting for somebody who is dead, with the controls gone and saving blocked.
- **Skills keep their promise** – True Shot, Crossbow Expertise, Lightning Damage and five more work as their text says.
- **Frost needs luck** – a frost weapon no longer freezes with every blow, and even bosses hit back now.
- **Fewer crashes** – when loading, saving and teleporting.

![The statue of the holy weapons: in the original it stays silent once a tomb was opened too early, with the mod it lets you choose the weapon you keep](docs/images/screens/holy-weapons.webp)

![Finnigan's trade window: in the original he has three cheap things, with the mod gold and potions](docs/images/screens/finnigan.webp)

**[The whole list of fixed bugs](docs/fixed-bugs.md)**

### Small comforts

Double click to run. Click on someone far away, and the hero walks there before he talks.

**Every feature in detail:** [v0.05](docs/versions/v0.05.md) · [v0.04](docs/versions/v0.04.md) · [v0.03](docs/versions/v0.03.md) · [v0.02](docs/versions/v0.02.md) · [v0.01](docs/versions/v0.01.md)

## Good to know

- **How far it is tested:** the AI assistant tested the fixes one by one in automated runs. No human has played through the whole game with them. If something looks wrong, please [report it](docs/help.md).
- **Your savegames:** the program copies them before every installation and update, to `savegames-backup-v<version>` in the game folder. Corrected story rules stay in your saves, also without the mod.
- **Too much of a change?** Every fix and feature [can be switched off](docs/configuration.md) on its own.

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
