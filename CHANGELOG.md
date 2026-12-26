# Changelog

## v0.03 – 2026-12-23

Larian fixed many faults of the game in patches for the CD version, but Steam and GOG sell an edition that lacks many of these fixes. v0.03 brings them back with code of our own, and corrects some faults that no patch ever fixed.

Bug fixes: 36 faults of the game are corrected, each with its own switch in `[Fixes]`. All are on by default. A 37th switch, off by default, lets spirit resistance protect against frost of weapons and traps. What each one does: [docs/versions/v0.03.md](docs/versions/v0.03.md).

**Please note:** the AI assistant tested the fixes one by one in automated runs, partly from prepared saves. No human has played through the whole game with them, so side effects later in the story cannot be ruled out. Corrected story rules are written into your next save and stay there, also without the mod.

### New: a copy of your savegames

- At the first start with v0.03 the mod copies the folder `savegames` once to `savegames-backup-v0.03` in the game folder, before the game runs. This start takes longer when there are many saves, and the copy needs as much disk space as your saves. The mod only reads `savegames` and never changes or deletes the finished copy, also not when it is uninstalled. If the copy fails, a note in the game says so: then copy the folder by hand before you load or save. Switch: `[General] SaveBackup`.

### Fixed: quests and dialogs

- Broken Wheel: Pedro waits until the hero has the clue, instead of attacking and making the quest unsolvable.
- Merchants Guild: Malcolm accepts the 10,000 gold, and takes them once.
- Zaknadrix and Mardaneus: talks that could end in a dead end lead on, for Zaknadrix also in saves that are already stuck; Mardaneus can be told of George's murderer in the council too.
- Trevor hears the report on Tingalf, and pays for it, only after he has asked for proof; a report missing in a save of patch 1.34 comes back.
- Slasher: the scene with Smiruk ends when the hero answers with an attack; before, saving stayed blocked.
- The fight with the trolls at the bridge starts when the hero sees them, not out of sight; the guards no longer call a hero a coward who never saw it.
- Corinna recognises the right wine, Malachias takes a gold piece in every talk, Joram no longer calls Mardaneus sick after the cure, Sir Markham speaks only when the ambush is over.
- In the vampire's cave neither the hero nor the vampire can die before the scene is over.
- Dr. Elrath's key can no longer be used up too early, and Tipsix' key exists even if Tipsix is exposed or dead too soon.
- Rob's bottle stays when the hero uses it; Joram can no longer be killed.
- The game can be saved in Zombie Jake's cellar before the hero has found him.
- The storm ends with the talking tree, the town crier's scene plays once, Victor and Antoinette no longer come back, Ralph's scene gives the controls back itself.
- Finnigan's magic lockpicks no longer vanish for good when the hero lays them on the ground; lost ones show up again.
- Timmy's scene no longer starts up on the hill among the orcs.
- Finnigan sells his own goods and has gold. In return he no longer trades with a hero he clearly dislikes, as in patch 1.34.

### Fixed: crashes and saves

- No crash any more after about a hundred loads in one sitting.
- Games that go back to a save of patch 1.33 or 1.34 can be saved, and no longer crash because of a guard in Verdistis who stood in the middle of a command.
- Skills from worn items no longer change the hero's sight and resistances for good, neither by saving and loading nor by taking the item off. Values that are already wrong in an old save stay.

### Fixed: fights, exploits, movies

- An enemy killed by a blow that also stuns it no longer stays in the death pose without a corpse and loot.
- Closed: items or gold from negative numbers, items doubled in a pause, stacks lost when splitting is cancelled, resurrected enemies that turn hostile and give experience again.
- Optional, off by default (`FrostResistance=1`): spirit resistance protects against frost of weapons and traps, as it does against the spell Freeze – for enemies and for the hero.
- Movies follow the sound options and go on after Alt+Tab.

### Changed

- stb_truetype 1.28 for the bundled fonts (no visible change).

### Updating from v0.02

Windows and Steam Deck: unpack the new zip into the game folder and replace all files. dgVoodoo2 stays at 2.87.6, so the setup need not run again on Windows; the launch options on the Steam Deck stay. `RivellonRenewed.ini` is replaced by the new one – note your own changes first. If you come from v0.01 on Windows, run `RivellonRenewed-Setup.cmd` and choose **1** again. The first start copies your savegames.

### Known issues

- After the scene in the vampire's cave the bats can kill the hero, who then has almost no health left (the game does the same without the mod): fight them first, or pause right after the scene and drink a healing potion.
- After starting a new game the world can stay black with "Game paused" in a corner – click once into the game to continue.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- The frame-rate display (and the start banner in its first seconds) can appear in a save's preview picture.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe`.
- With dgVoodoo2 the Steam overlay does not show.
- The Russian edition (1.0061) is best effort, and some of the fixes do nothing there; a Steam Machine is expected to work like the Steam Deck but is not tested.

## v0.02 – 2026-11-29

The sight package: the hero sees, shoots and lights his way up to the screen's edge, not only to the edge of the 800×600 screen the game was made for – with the balance kept. Windows and Steam Deck.

### New

- The hero sees persons and monsters up to the screen's edge at every resolution; sight bonuses keep their size.
- His bow reaches what he sees, and arrows fly as far as their target. His own arrows aim ahead of a walking target and fly faster with each step of Elven Sight, and Elven Sight's skill text says by how much; enemy archers aim and shoot as in the game.
- Enemies watching him see farther in proportion, so the balance stays; a sneaking Survivor they see as in the game.
- The light circle around him grows with the screen and with each step of Ranger sight (its skill text says so), and no longer goes out at a dungeon's north walls.
- The game's 3D shadows are on at every start, so walls block the light circle; the choice on the performance page is kept.
- A click on a far person makes the hero go up to it before the dialog opens.
- The Wizard swaps places with any person on screen.
- The minimap shows the persons seen on screen, and the black shroud lifts as far as the light circle reaches.
- dgVoodoo2 2.87.6 (the setup updates the files of an earlier setup).

Every feature can be switched off in `RivellonRenewed.ini` (`[Sight]`, `[Features] Shadows`; `[Sight] Combat=original` keeps the original combat reach). Details: [docs/versions/v0.02.md](docs/versions/v0.02.md).

### Updating from v0.01

Windows: unpack the new zip into the game folder and replace all files, then run `RivellonRenewed-Setup.cmd` and choose **1** again (it updates dgVoodoo2). `RivellonRenewed.ini` is replaced by the new one – note your own changes first. Steam Deck: unpack and replace all files; the launch options stay.

### Known issues

- After starting a new game the world can stay black with "Game paused" in a corner – click once into the game to continue.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- The frame-rate display (and the start banner in its first seconds) can appear in a save's preview picture.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe`.
- With dgVoodoo2 the Steam overlay does not show.
- The Russian edition (1.0061) is best effort; a Steam Machine is expected to work like the Steam Deck but is not tested.

## v0.01 – 2026-10-31

First release. Its features: [docs/versions/v0.01.md](docs/versions/v0.01.md), their settings: [docs/configuration.md](docs/configuration.md).

## Steps

One line per finished step, newest first (`docs/test-results.md` for the tests); steps up to the v0.01 release: [docs/archive/changelog-2026-10.md](docs/archive/changelog-2026-10.md).

| Date | Step |
|---|---|
| 2026-12-26 | v0.03 tested with GOG's files on the Deck: English passed, Russian with `FontHook=0` (T1.92-D); shroud notes corrected: entering a dungeon does not reveal it (`docs/re/minimap-shroud.md`) |
| 2026-12-23 | GOG edition compared with Steam: the same program but for 8 bytes, also for Russian; the international program runs with Steam's Russian data (T1.91-D, `docs/re/game-version.md`) |
| 2026-12-23 | v0.03 released on GitHub |
| 2026-12-23 | Stun of weapons read in the code: it checks spirit resistance, unlike frost; the fixes for frost and stuck corpses do not match the Russian EXE (`docs/re/frost.md`) |
| 2026-12-23 | v0.03-rc1: all changes together tested on Windows in German, English and French and on the Deck, with installation and removal (T1.89-W, T1.89-D) |
| 2026-12-23 | Pages for players brought to v0.03: README ("Latest update", "Previous updates"), `docs/versions/v0.03.md`, configuration with all `[Fixes]` settings, help, installation |
| 2026-12-23 | v0.03: the mod copies `savegames` once to `savegames-backup-v0.03` before the game runs (`[General] SaveBackup`) |
| 2026-12-23 | v0.03: Finnigan's lockpicks, Timmy's scene, frost and spirit resistance (off by default), tested on Windows (T1.88-W; `docs/re/finnigan.md`, `regions.md`, `frost.md`) |
| 2026-12-23 | What the bug research for v0.03 taught us: kinds of faults, search and fix, what a save keeps (`docs/re/bug-patterns.md`); a search for story conditions that can never be true finds two new candidates (Otho's pigs, Gavanariel) |
| 2026-12-23 | v0.03: `StoryVampire` on by default after a measurement on the Deck; final run of the Verdistis guard on the Deck passed (T1.88-D) |
| 2026-12-23 | New GitHub pages for v0.02 published, with pictures (README, installation, configuration, help, one page per version); `Test-Encoding.ps1` checks for garbled characters before and after publishing |
| 2026-12-23 | v0.03: crash after loading saves of patch 1.34 fixed (guard of Verdistis, `docs/re/move-scripts.md`; T1.87-W) |
| 2026-12-23 | v0.03: seven more story and dialog fixes, Trevor and the trolls at the bridge, tested on Windows and the Deck (T1.85-D, T1.85-W, T1.86-D); `StoryVampire` off by default |
| 2026-12-22 | GitHub pages rebuilt for players: README with the features of each version as short points, one page per version (`docs/versions/`, replaces `docs/features.md`), installation for Windows and the Steam Deck, configuration, help, how the mod is made, building; the README describes the released version only |
| 2026-12-22 | Digital versions 1.004A to 1.0062A: what is known of their changes (`docs/re/patch-134.md`); docs split (`docs/fixes.md`, `docs/re/story-files.md`, `docs/re/item-skills.md`) |
| 2026-12-22 | v0.03: all fixes merged into one build and tested on Windows in DE and EN and on the Deck (T1.78-W to T1.84-D); the fix for the Demon of Lies dropped, because the EXE already counts any killer as the hero (`docs/rejected.md`) |
| 2026-12-22 | v0.03: Rob's bottle, Victor and Antoinette, Garth's trade, movie volume; crash in the dwarf king's throne room not reproduced (T1.82-D, `docs/re/engine-bugs.md`) |
| 2026-12-22 | v0.03: dialogs corrected while the game reads them (Mardaneus, Zaknadrix), Dr. Elrath's key, bonuses of removed items (T1.80-D, `docs/re/dialogs.md`) |
| 2026-12-22 | v0.03: saving games that come from patch 1.33/1.34 (T1.77-D); Zombie Jake's cellar, Joram, Tipsix' key (T1.79-D) |
| 2026-12-22 | v0.03: five exploit fixes and the first story fixes, corrected in a temporary copy of the story file (`docs/re/exploits.md`, `docs/re/story-fixes.md`); fix for the crash after about a hundred loads (T1.76-D) |
| 2026-12-22 | The working instructions for the AI assistant moved out of the public repo (`docs/decisions.md`) |
| 2026-12-22 | v0.03: load file fix built (`[Fixes] LoadFileLeak`, on by default) – the hero's `.key` file is closed after reading, so repeated loads no longer use up the game's 256 streams; passed on the Deck, not yet tested on Windows (T1.76-D); probe command `hold` |
| 2026-12-22 | v0.03 research: crash after about a hundred loads in one sitting explained – every load leaves the hero's `.key` file open twice until the game's limit of 256 is reached, with and without the mod (T1.75-D, `docs/re/load-leak.md`); the bow crash is closed as likely fixed in 1.0062A |
| 2026-12-22 | Release notes of v0.02 on GitHub repaired (garbled characters); `Publish-Release.ps1` reads git's output as UTF-8 |
| 2026-12-19 | v0.03 research: saves of a game patched to 1.34 load in 1.0062A with the Steam story merged in, saving them again crashes the game (T1.74-W, `docs/re/patch-134.md`); Steam's story data differs from 1.34 in only 28 places |
| 2026-12-19 | v0.03 research: patches 1.31 and 1.32 are SafeDisc-encrypted, no code comparison; their readable function tables show where 1.32 changed code – 1.0062A most likely contains the polymorph fix and likely the bow fix (`docs/re/patch-134.md`, `docs/re/engine-bugs.md`) |
| 2026-12-19 | v0.03 research: no polymorph recursion found in 1.0062A, in the code or on the Deck (T1.73-D); found instead: a polymorphed target never turns back (`docs/re/engine-bugs.md`); the probe can cast effects and logs class changes |
| 2026-12-19 | v0.03 research: crash after a load while standing with a bow not reproduced so far (T1.72-D), no difference to the 1.34 EXE found yet (`docs/re/engine-bugs.md`); probe logs the hero's action and crashes |
| 2026-12-19 | v0.03: death animation fix built (`[Fixes] DeathAnimation`, on by default) – an enemy killed by a blow that also stuns becomes a corpse on time; passed on the Deck and on Windows in DE and EN (T1.71-D, T1.71-W) |
| 2026-12-19 | v0.03: frost deaths reproduced on the Deck, cause found – an uninitialized field in the death animation when the killing blow also stuns (T1.70-D, `docs/re/engine-bugs.md`); item skill fix passed on the Deck (T1.69-D); bug tests on the Deck: research probe `tools/probe/`, `deck.sh` paths, step `save` |
| 2026-12-19 | v0.03: item skill fix built (`[Fixes] ItemSkills`, on by default) – loading keeps the saved base sight and resistances, items the game refuses while loading are marked correctly; tested in DE and EN (T1.69-W); test runner step `drag` |
| 2026-12-19 | v0.03: the item skill bug confirmed in game (T1.68-W) – with Ranger sight and Antimagic on a worn item every save and load adds +1 base sight and +5 to all base resistances (`docs/re/engine-bugs.md`) |
| 2026-12-19 | v0.03 research: causes of known engine bugs read in the code and compared with the 1.34 EXE – 1.0062A lacks the 1.34 fix for item skills raising base stats on every load; weapon and arrow frost checks no resistance; weak point of the frost deaths found, trigger open (`docs/re/engine-bugs.md`) |
| 2026-12-06 | Dev tools: yt-dlp 2026.12.06 (SHA-256 checked); CMake stays 4.4.4 until winget offers 4.5.1 (`docs/decisions.md`) |
| 2026-12-06 | v0.03 step 1: stb_truetype v1.28 (`9f755b6`, pinned in `CMakeLists.txt`) – every glyph of the five bundled fonts byte-identical with v1.26 (871,650 renders, heights 8–72, weights 400/700), in game the text of letter, book, tooltips, dialog and diary pixel-identical in DE and EN (T1.67-W) |
| 2026-12-06 | Findings shared with OpenDivine (issue `vvoland/opendivine#25`: arrow collision, the hero's sight and what depends on it, minimap and shroud reveal, the light circle at north walls, smaller ones), every claim re-checked in the EXE first – corrections: one projectile spawner flies at speed 4.0 (`docs/re/projectiles.md`), the fight controller list is a table (`docs/re/combat-sight.md`); README thanks ordered by importance with vvoland, minor sources only in `docs/credits.md` |
| 2026-12-06 | Dev environment on a new laptop (Intel Iris Xe, 150 % scaling, current tool versions, Smart App Control off) checked, first start passed (T1.66-W); the project moved to `C:\dev\rivellon-renewed` (all game copies and data below it, no D: junctions); git and Claude hooks no longer depend on the folder path (`docs/re/environment.md`, `docs/dev/pitfalls.md`) |
| 2026-11-29 | v0.02 released: tag `v0.02` on `2f688b6`, GitHub release with `RivellonRenewed-0.02.zip` (SHA-256 `263cee41…`, the same files as rc2) after the README install test (T1.64-W); `Publish-Release.ps1` fixed for its first real run (prompt, dist folder); the v0.01 release text lost its draft header; docs split under 15 KB: pitfalls in `docs/dev/pitfalls.md`, steps before v0.01 in `docs/archive/changelog-2026-10.md` |
| 2026-11-29 | v0.02 dependencies: dgVoodoo2 2.87.6, the setup updates the dgVoodoo2 files an earlier setup installed (T1.59-W); Ultimate ASI Loader stays 9.7.4 because Windows Defender flags 10.0.5 (`docs/rejected.md`); the release script scans every file of the zip with Windows Defender; release checks of rc1/rc2 and the Deck acceptance passed (T1.60-W, T1.61-D, T1.63-W) |
| 2026-11-29 | v0.02: 3D shadows on at every start (`[Features] Shadows`), so walls block the hero's light circle; research: "3D shadows" is field `+0x24` of the renderer's configuration block, kept in `slashed-d3d6.cfg`, and without it walls cast no shadow (`docs/re/lighting.md`, `docs/re/renderer-d3d6.md`) (T1.62) |
| 2026-11-29 | The sight package (v0.02 step 1, fourteen branches) merged into `main`; docs split under 15 KB: sight decisions in `docs/decisions-sight.md`, ranged attacks and enemy perception in `docs/re/combat-sight.md`, test results of 2026-10 in `docs/archive/test-results-2026-10.md` |
| 2026-11-28 | Research tools: Poppler 26.09.0 turns the game's manual and story PDFs into searchable text (`docs/dev/research-tools.md`) |
| 2026-11-28 | Research: True Sight, Blind, Wizard's Sight/Eagle Eye do not depend on the larger sight (no change needed); the Survivor's divine skills unlock in the last chapter by the story call `EnableDivineSkills`; Translocate keeps its long reach (`docs/re/skills.md`) |
| 2026-11-28 | v0.02 step 1 (cont.): the Wizard's swap reaches every person on screen with the larger sight, `[Sight] Combat=original` keeps the original reach (a person beyond it: "I can't do that here"); RE: teleport and the swap test no sight or distance, the Survivor's divine skills unlock only in the last chapter (story call `EnableDivineSkills`) (T1.57-W, T1.58-W) |
| 2026-11-28 | v0.02 step 1 (cont.): Ranger sight widens the hero's light circle by 1/14 per step, its skill text shows the sight bonus and 7 % per step (DE/EN/FR, `[Sight] RangerSight`); enemies see a sneaking Survivor with their own sight, as the levels were made for (no switch; `Combat=original` turns the larger enemy sight off); RE: the sneak flag and Embrace Shadows' different hiding (T1.55-W, T1.56-W) |
| 2026-11-27 | Research sources: Raan's StoryEditor (MIT, decompiles and rebuilds the story data) and OpenDivine's new topics (region polygons, zone music, cell grid; parts written with an AI) in `docs/re/README.md` |
| 2026-11-12 | Dev data moved to the HDD: game copies, backups, downloads, screenshots and test saves live in `D:\dev`, each reached through a junction `C:\dev\<name>` (`docs/dev/workflow.md`) |
| 2026-11-02 | Test tools: the test runner picks saves by name (step `save <name>`), so new test saves no longer shift the sequences; new sequence for the talk distance (F83, T1.54-W); display scaling pitfall noted (`docs/dev/workflow.md`) |
| 2026-11-01 | v0.02 step 1 (cont.): the dungeon floor near north walls counts as inside as on an 800×600 screen, so the hero's light circle no longer goes out there (`[Sight] InsideFloor`); research: the floor's inside test uses the screen's top edge, light levels and wall boxes in `slash1.dll` (`docs/re/lighting.md`) |
| 2026-11-01 | v0.02 step 1 (cont.): Elven Sight's skill text shows the total sight bonus and the arrows' speed and lead per step (DE/EN/FR, with `AimLead`/`ArrowSpeed=skill`), saves keep the game's text; research: skill texts come from `skills.txt` and from saves (`docs/re/skills.md`); test script step `exec`, test aid `Set-ElvenSight.ps1` |
| 2026-11-01 | v0.02 step 1 (cont.): the hero's arrows lead walking targets and fly faster by his Elven Sight (`[Sight] AimLead=skill`, `ArrowSpeed=skill`, 100–200 %), other archers keep the game's aim and speed; test hotkeys `[Keys] CycleAimLead`/`CycleArrowSpeed` (unbound); research: Elven Sight level in the skill objects (`docs/re/visibility.md`); the hero's light circle going out at north walls is the game's own behavior at high resolutions (`docs/re/lighting.md`) |
| 2026-11-01 | v0.02 step 1 (cont.): the minimap marks persons within the larger sight (`[Sight] Minimap`) and the shroud lifts around the hero as far as the light circle (`[Sight] Reveal`); research: minimap marker pass and shroud reveal sized by the hero's sight, in `div.exe` and `slash1.dll` (`docs/re/minimap-shroud.md`) |
| 2026-11-01 | v0.02 step 1 (cont.): a click on a far person makes the hero go up to it (runs from afar, walks the last 2 tiles beyond the distance) before the game's dialog request goes on (`[Sight] TalkDistance=3`, T1.49-W); research: click on a person → story event `0x50DA50`, click move and free spot search (`docs/re/visibility.md`) |
| 2026-11-01 | v0.02 step 1 (cont.): the hero's light circle grows with the screen height (`[Sight] LightCircle`); its radii are constants in the game's code, not the light library's player lights (`docs/re/lighting.md`, found with a probe on the render layer's methods) |
| 2026-11-01 | v0.02 step 1 (cont.): arrows fly until their aim point and lead walking targets by the flight time beyond the original reach (`[Sight] AimLead`, T1.47-W pending); research: arrow flight (`docs/re/projectiles.md`) and the light library / hero light circle (`docs/re/lighting.md`, source of the circle still open); rule 10 names the game's own files (DLLs, data archives) and the bundled third-party libraries |
| 2026-11-01 | v0.02 step 1 (cont.): bow range follows the hero's sight, enemies notice and attack him from farther in proportion to their own sight, friendly NPCs and story events unchanged (`[Sight] Combat`); 2-tile margin beyond the screen edge; `Clicks=follow` confirmed (T1.44-W, T1.46-W in part) |
| 2026-11-01 | Rules: leads from other mods' published source before own RE; rule 4 allows default-on rule changes that keep the original balance; v0.01 release date corrected to 2026-10-31 |
| 2026-10-31 | v0.02 step 1: sight values measured (T1.42-W), the hero's sight grows with the screen width (`[Sight] Range`, `Clicks`), tested in DE and EN (T1.43-W) |
| 2026-10-31 | Dev tools: CMake 4.4.5 (v0.01 rebuilt byte-identical), Ghidra 12.2 with JDK 25 |
| 2026-10-31 | `/release` also reports updates of the dev tools (table in `docs/re/environment.md`, GitHub CLI added) |
| 2026-10-31 | Knowledge base: "Touches" column and "Other sources" in `docs/re/README.md`, conflict check in the feature workflow |
| 2026-10-31 | Docs split by the size rule: research tools into `docs/dev/research-tools.md`, runtime coverage into `docs/re/coverage.md` |
| 2026-10-31 | Research after v0.01: how the hero's sight is built and that it also gates click targeting (`docs/re/visibility.md`), the `mplayer` block is the single-player command bus (`docs/re/engine-map.md`), video research tools (yt-dlp, FFmpeg, faster-whisper) |
| 2026-10-31 | Release publishing by script: `Publish-Release.ps1` tags the tested zip's commit and creates the GitHub release with notes from `CHANGELOG.md`; README badges in the banner's colors |
| 2026-10-31 | v0.01 released: repo public, tag `v0.01` on `c43e512`, GitHub release with `RivellonRenewed-0.01.zip` and its SHA-256; README badges (latest tag, release date, commits since release) |
