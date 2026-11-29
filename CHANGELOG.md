# Changelog

## Unreleased

Nothing yet.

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

Every feature can be switched off in `RivellonRenewed.ini` (`[Sight]`, `[Features] Shadows`; `[Sight] Combat=original` keeps the original combat reach). Details: [docs/features.md](docs/features.md#the-hero-sees-to-the-screens-edge).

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

First release. Its features: [README.md](README.md#features), in detail with their settings: [docs/features.md](docs/features.md).

## Steps

One line per finished step, newest first (`docs/test-results.md` for the tests).

| Date | Step |
|---|---|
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
| 2026-10-30 | v0.01 step 7.6: release checks (versions kept, coverage and docs reports), secret scan and history rewrite before going public (T1.39-W); release zip `RivellonRenewed-0.01.zip` – same files as rc1 |
| 2026-10-30 | v0.01 step 7.5: release test of rc1 by the human passed on Windows and the Deck (T1.38-W/-D); README Deck installation clarified, known issue for the paused new-game start; `/release` and wrap-up check test coverage |
| 2026-10-30 | Automated tests in borderless full screen by default (`-Windowed` for the old way, all-black shots kept); release check of rc1 passed in DE and EN incl. a new-game start (T1.37-W) |
| 2026-10-30 | v0.01 step 7.4: README for players (install/uninstall on Windows and Deck, known issues, thanks, AI note), banner, `THIRD-PARTY-NOTICES.md`, `docs/features.md`, `docs/how-the-game-works.md` |
| 2026-10-30 | Release zip ships the MinHook license (BSD-2 notice) (T1.36-W) |
| 2026-10-30 | Original menu face identified as Lombardic (Marty Snyder's shareware copy of Goudy's capitals) – not usable (license) |
| 2026-10-30 | Reproducible builds: the same commit gives a byte-identical release zip (T1.35-W) |
| 2026-10-30 | v0.01 step 7.3: release script – clean build from a commit, ASI loader and its license fetched and SHA-256 checked, zip with its SHA-256 (T1.34-W) |
| 2026-10-30 | v0.01 step 7.2 done: installation without settings – setup by double click passed (T1.32-W); black screen at a new game not reproduced (T1.33-W) |
| 2026-10-25 | Setup script: downloads the pinned dgVoodoo2 (progress, SHA-256 check) and uninstalls the mod; full-screen movies off by default (T1.31-W) |
| 2026-10-25 | Resolution picked by the mod, full-screen movies, dgVoodoo aspect scaling; fresh Steam install analyzed (T1.28-W, T1.29-W, T1.30-D) |
| 2026-10-25 | Play copy `dd-play` updated to the T1.27 build |
| 2026-10-25 | v0.01 step 7.1: docs cleanup – small session context, one place per fact, old full texts in `docs/archive/` |
| 2026-10-25 | Phase 1 merged into `main`; release path for v0.01 planned |
| 2026-10-25 | Dialog and overlay in the bundled DejaVu Sans Condensed Bold, no system fonts (T1.27) |
| 2026-10-25 | Plan B accepted on the Deck after a clean install (T1.26-D) – Phase 1 step 7 done |
| 2026-10-24 | Own rasterizer for the bundled faces: stb_truetype with GDI's sizing and bold repeated, `[Fonts] Raster` (T1.25-W) |
| 2026-10-24 | Deck test of Phase 1 (T1.24-D): mod runs under Proton; faces narrower through Wine's bold → plan B |
| 2026-10-24 | Bug round: own key repeat for text fields (T1.23-W), Ctrl+Shift+F2 with a potion on F2 (T1.22-W), black screen not reproduced (T1.21-W) |
| 2026-10-24 | Borderless full screen via dgVoodoo, F10/Alt menu-key fix (T1.20-W) |
| 2026-10-24 | Walk radius as fixed pixels and double click run, movement RE (T1.19-W) |
| 2026-10-23 | Own option arrows, "v0.01" banner, fog switch, short menu labels (T1.18-W) |
| 2026-10-23 | Play sessions in `dd-play`: coverage 55 % of the game code, play-test log, sight-range RE (TRE.1-W) |
| 2026-10-23 | Engine map of `div.exe`, function coverage tool, play copy `dd-play` |
| 2026-10-23 | Glyph renderer R5: capitals matched on all letters, ink below the line top, banner in the game's look (T1.17-W) |
| 2026-10-23 | Glyph renderer R4: menu arrow glyphs kept, remaining screens (T1.16-W) |
| 2026-10-23 | Glyph renderer R3: file behind each face logged, FR/RU spot test (T1.15-W) |
| 2026-10-23 | Glyph renderer R2: faces per family in the mod (T1.14-W) |
| 2026-10-23 | Glyph renderer R1: shared text style renderer `src/text`, version 0.01 |
| 2026-10-22 | Own glyph tables for the bitmap fonts: analysis and proof of concept (T1.13-W) |
| 2026-10-22 | Font choice per family from comparison sheets in the game's look, measured styles |
| 2026-10-21 | Overlay start banner, FPS off by default with a toggle hotkey (T1.12-W) |
| 2026-10-20 | dgVoodoo watermark switch (T1.11-W) |
| 2026-10-20 | Renamed to Rivellon Renewed (T1.10-W) |
| 2026-10-20 | Font mode: original text colors (T1.9-W), Backspace and letter-spacing fixes, input script for test runs, log history |
| 2026-10-19 | Language check FR/RU, charset setting, Russian edition best effort (T1.8-W) |
| 2026-10-19 | Font mode: `use8bitfont 0` in memory (T1.7-W) |
| 2026-10-18 | Font hook for game texts and shared font chain; font families identified, `ddmod_fontpreview` |
| 2026-10-18 | Phase 1 step 6: minimal overlay via `CD3D6VideoMem` at `DllSlashedEndFrame` (T1.6-W) |
| 2026-10-18 | Phase 1 step 5: deferred start, `WH_GETMESSAGE` input hook, `[Keys]` hotkeys (T1.5-W) |
| 2026-10-18 | Phase 1 step 4: signature scanner, hook manager, EXE hash check (T1.4-W) |
| 2026-10-18 | Phase 1 steps 1–3: ASI plugin, log, INI (T1.1-W) |
| 2026-10-18 | Phase 0 done: target 1.0062A, overlay plan, dgVoodoo2 on Windows only (T0.6-W, T0.6-D) |
| 2026-10-17 | Phase 0 started: repo, rules, import analysis, patch 1.34A contents |
