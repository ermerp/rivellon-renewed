# Credits and sources

Everything from others that Rivellon Renewed uses – code, data, tools, knowledge, ideas, also mere inspiration – with who made it and where it is. A line is added the moment we use something (project rule 14), so the README can credit it. Pinned versions: `docs/re/environment.md`.

## Shipped with the mod or fetched by it

- **Ultimate ASI Loader** – ThirteenAG, `github.com/ThirteenAG/Ultimate-ASI-Loader` (MIT); loads `RivellonRenewed.asi`, shipped as `winmm.dll`.
- **dgVoodoo2** – Dege, `github.com/dege-diosg/dgVoodoo2`; DirectX wrapper for borderless full screen and scaling, downloaded by the setup.
- **MinHook** – Tsuda Kageyu, `github.com/TsudaKageyu/minhook` (BSD-2), with the Hacker Disassembler Engine 32 by Vyacheslav Patkov (BSD-2); function hooks.
- **stb_truetype** – Sean Barrett, `github.com/nothings/stb` (public domain / MIT); outlines of the bundled faces.
- **Fonts** (via `github.com/google/fonts`, OFL): Uncial Antiqua, Fondamento and Marcellus SC by Brian J. Bonislawsky (Astigmatic); Almendra SC by Ana Sanfelippo. **DejaVu Sans Condensed Bold** – DejaVu fonts team, `dejavu-fonts.github.io` (Bitstream Vera license).

## Knowledge and leads

- **atom0s** (Steam forum, 2020): the one-byte developer-mode patch of `div.exe` 1.0062A – the lead for `docs/re/developer-mode.md` (we never patch the EXE). His divproxy (`github.com/atom0s/divproxy`, AGPL-3.0): the skill point cheat's byte pattern led to the free skill points (`0x7467FC` `+0x20`) and its bonus point cheat's pattern to the hero's free attribute points (array behind `0x7454C0`, index 0; used by our test helpers); its type layouts confirmed the stats fields, all checked in our EXE (`docs/re/visibility.md`), and its agent class layout pointed to the class light field (`agent_light`, `docs/re/lighting.md`); its field names helped to sort the differences in the start data (`docs/re/patch-134.md`); no code taken.
- **Steam forum** (author not recorded): the name "divineevent.dat" for the key event file (`docs/re/key-events.md`).
- **Raanar**, Divinity_Graphics_Extender (`github.com/Raan/Divinity_Graphics_Extender`, README only): sprite packs are decodable and re-encodable, size fixed on import – shaped the plan for HD sprites (`docs/re/file-formats.md`).
- **Divinity Wiki** (Fandom, `divinity.fandom.com`): its heading font, from Larian's Divinity II fansite kit, identified the original menu face as Lombardic; **DaFont** (`dafont.com/lombardic.font`) holds the original package with the author's readme – the license terms (`docs/re/fonts-mod.md`).
- **Ry.Morrow** (YouTube, `youtube.com/@ry.morrow`): three videos on Divine Divinity as a first-time player today – Impressions (`youtube.com/watch?v=A-X-WXEi52I`, 2026-04-01), Beginner's Guide (`youtube.com/watch?v=IC6wEYPu2y4`, 2026-04-22), Review (`youtube.com/watch?v=d6iXilG0qq8`, 2026-06-30): the lead to the F10 softlock (`docs/re/input.md`), confirmation of the readability problem at today's resolutions (the 1280×720 recommendation on a 1440p screen) and the reports of crashes with Windows' full-screen optimizations (README known issues).
- **Stabbey_the_Clown**, Divine Divinity Let's Play (Let's Play Archive, `lparchive.org/Divine-Divinity`, updates 126 and 128): the Survivor's 24 + 8 skills and the "Path of the Divine" with its English skill names – the lead that the divine skills are real content of the last chapter (`docs/re/skills.md`).
- **Magilla Grodd** (YouTube, `youtube.com/@magillagrodd`): videos on patching Divine Divinity – the patch history (the lost 1.33/1.34 fixes and the lost source code) behind the choice of 1.0062A (`docs/decisions.md`, `docs/re/game-version.md`) and the setup of the dgVoodoo2 wrapper (`docs/re/environment.md`).
- **vvoland**, OpenDivine (`github.com/vvoland/opendivine`, GPL-3.0, its `re_docs/messages.md`): the lead that the `mplayer` code is the command bus used in single-player too – checked in our EXE and written in our own words (`docs/re/engine-map.md`); its `re_docs/formats/props.md`: the layout of `dat\props.000`, checked with an own parser (`docs/re/file-formats.md`); its `re_docs/combat.md` and `npc-ai.md`: the ranged fire-time roll and the NPC perception scan as leads for ranged attack range and enemy sight (`docs/re/visibility.md`); its `re_docs/projectiles.md`, `agent.md` and `pathfinding.md`: the arrow spawner chain, collision and an agent's per-tick velocity as leads for the arrow lead and reach (`docs/re/projectiles.md`); its `re_docs/formats/shroud.md` and `formats/automap.md`: the shroud buffer, its flag bits, the region mask with `region.005`/`region.007` and the minimap's source file as leads for the minimap and shroud fixes (`docs/re/minimap-shroud.md`); its `re_docs/lighting.md` and `formats/cmp.md` (archive layout and name obfuscation of `dat\flat.cmp`): leads for the light library (`docs/re/lighting.md`); its `re_docs/agent.md` table of the `+0x220` flag bits: the lead to the sneak flag's setter (`docs/re/visibility.md`); no code taken. Its `stats.md`, `skills-magic.md` and `combat.md`: stats object, spell records and effect ids as leads for the engine bugs (`docs/re/engine-bugs.md`); its `items.md` and `formats/itemgen.md`: the skill list in the item type and the "generated" flag (same file).
- **RPGWatch** (`rpgwatch.com`, info page "Divinity Patches"): Larian's notes for 1.31–1.34 by version and the English patches themselves (`docs/re/patch-134.md`).
- **OGDB** (`ogdb.eu`, article "Divine Divinity und sein Versionschaos" by Notarzt): the history of the digital versions and the notes of 1.004A (`docs/re/patch-134.md`).
- **Worthplaying** (`worthplaying.com`, news of 2002-10-02): keeps Larian's notes for the 1.32 hotfix – the exact wording of the bow crash, polymorph and teleport fixes (`docs/re/engine-bugs.md`).
- **GamesXtreme** (`gamesxtreme.com`, article 886): Larian's notes for the patches in another printing – the wording of the story fixes (`docs/re/story-fixes.md`), also the leads to Finnigan's shop and Timmy's scene (`docs/re/finnigan.md`, `docs/re/regions.md`).
- **Redump** (`redump.org`): the checksums that show the CD images we compared to be true copies (`docs/re/patch-134.md`).
- **usernameak**, OsirisRE (`github.com/usernameak/OsirisRE`): Osiris notes and `osi_extender` as `.asi` – the mod is built to coexist with it (`docs/decisions.md`).
- **Speed Demos Archive** (`kb.speeddemosarchive.com/Divine_Divinity`), **Let's Play Archive** and a **Steam discussion** on bugs: the player steps of the exploits that `[Fixes]` closes.
- **Chordian** – 51 English savegames over the whole game (2004, hosted by PC Savegames, `nicouzouf.com`), used for research and tests, not shipped: showed which story version patched games carry.
- **Raan**, DivineDivinity_StoryEditor (`github.com/Raan/DivineDivinity_StoryEditor`, MIT, source read, no code copied) and the notes of **OpenDivine** (above) on Osiris and monologues: leads for the layout of `story.000` and the course of scenes (`docs/re/story-fixes.md`).

## Tools used in development

Ghidra (NSA), x32dbg, Cheat Engine, CMake, MSVC build tools, 7-Zip; Shields.io (`shields.io`) for the README badges; GitHub CLI (`cli.github.com`) for publishing releases; yt-dlp (`github.com/yt-dlp/yt-dlp`), FFmpeg (`ffmpeg.org`, build by BtbN) and faster-whisper (SYSTRAN, `github.com/SYSTRAN/faster-whisper`, with OpenAI's Whisper model) for reading video captions and transcripts in research; Claude Code (Anthropic) as development assistant – its memory guidance (`code.claude.com/docs/en/memory`) set the `CLAUDE.md` size limit.

## Game

Divine Divinity by Larian Studios – the mod changes nothing in the game's files and ships none of them; not affiliated with or endorsed by Larian Studios.
