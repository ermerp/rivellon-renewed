# CLAUDE.md – Rivellon Renewed

**Rivellon Renewed** – a modernization mod for Divine Divinity (Steam/GOG 1.0062A) as an `.asi` plugin loaded by Ultimate ASI Loader. Files in the game folder: `RivellonRenewed.asi/.ini/.log/.prev.log` and the folder `RivellonRenewed\` (`fonts\`, `logs\`); the file stem is set once in `CMakeLists.txt` (`MOD_FILE_STEM`). Internal identifiers keep the short name `ddmod` (namespace, CMake targets, `Install-DdMod`); local folder `C:\dev\rivellon-renewed\dd-modern`, GitHub repo `ermerp/rivellon-renewed`.

This file holds only rules that apply in every session. Workflows: `docs/dev/workflow.md`, pitfalls: `docs/dev/pitfalls.md`, Steam Deck: `docs/dev/steam-deck.md`.

## Where things are

| What | File |
|---|---|
| Status, next step, release path (local) | `local/PLAN.md` |
| Finished steps, release notes ("Unreleased") / feature list for players, feature details | `CHANGELOG.md` / `README.md` (short), `docs/versions/v<version>.md` |
| Pages for players: installation / all settings / known issues, questions, logs / index of all pages | `docs/install-windows.md`, `docs/install-steam-deck.md` / `docs/configuration.md` / `docs/help.md` / `docs/README.md` |
| How the mod is made (AI use, rules, tests) / build from source | `docs/how-it-is-made.md` / `docs/dev/building.md` |
| Long-term phases / decisions about planned work (local) | `local/roadmap.md` / `local/decisions-planned.md` |
| Decisions / rejected approaches (one line + why) | `docs/decisions.md` (plugin/engine: `docs/decisions-tech.md`, fonts: `docs/decisions-fonts.md`, sight: `docs/decisions-sight.md`) / `docs/rejected.md` |
| Incidents behind rules | `docs/lessons.md` |
| RE findings by topic (index first) | `docs/re/README.md`, open questions (local) in `local/open-questions.md` (seen in tests/play) and `local/open-questions-re.md` (research) |
| Test instructions for the human (local) / one-line results | `local/testing.md` / `docs/test-results.md` |
| Commands, tools / pitfalls / Deck / input sequences | `docs/dev/workflow.md` / `docs/dev/pitfalls.md` / `docs/dev/steam-deck.md` / `docs/dev/test-sequences.md` |
| Credits: everything used from others, also inspiration | `docs/credits.md` |
| Old full texts (not maintained, search only) | `docs/archive/` |

## Session start (`/catchup`)

Read this file, `local/PLAN.md`, the first 10 lines of the table in `CHANGELOG.md`, `git log --oneline -10` and `git status`. Everything else only when the task needs it.

## Session wrap-up (`/wrapup`)

- `local/PLAN.md` "Current status": replace, don't add – where we are, next concrete step, what waits for the human, state of the working copies.
- `CHANGELOG.md`: one line per finished step. A new or changed feature: a release-note line under "Unreleased" and its section with its settings in `docs/versions/v<next version>.md` (marked "not released yet"); the other pages for players describe only the version that can be downloaded and change with the release.
- `docs/decisions.md` / `docs/rejected.md`: one line each, with the reason. An incident that created a rule: one row in `docs/lessons.md`.
- A new or changed feature: is its test still right, is one missing (`tests/`, `docs/dev/test-sequences.md`, `local/Run-ReleaseCheck.ps1`)? Only a look at the files – propose, no game start.
- Findings into the matching `docs/re/<topic>.md` (a new file gets a line in `docs/re/README.md`); keep `local/open-questions.md` and `local/open-questions-re.md` current. Test results: one line in `docs/test-results.md`.
- New commands, tools and pitfalls go to `docs/dev/`, not here.
- **Size check:** a doc file (`.md`) over ~15 KB (except `docs/archive/`; scripts are split by their structure, not their size) → propose a split.
- **Commit, merge and push without asking** (English messages with the attribution line): docs on their own branch off `main`, merged `--no-ff`; then push `main` and `local/`. Unfinished or untested code stays on its branch, unpushed. Before the push, scan the new commits for private data (user path, e-mail, LAN addresses). Afterwards only `/clear` is needed.

## Language

- **Talk to the human in German.**
- **Everything in the repo is English:** code comments, commit messages, docs, `RivellonRenewed.ini` comments, log output.

## Fixed rules

1. **No Larian files in the repo** (EXE, DLLs, graphics, texts, audio, fonts, screenshots). Maintain `.gitignore`. **Exception – own screenshots that show features:** at most 12, WebP in `docs/images/screens/`; no game logo (main menu, load list, credits), movie scenes or extracted graphics, no editing with generative AI; with the first one the README gets the copyright line of `docs/decisions.md`.
2. **No decompiled code / pseudocode in the repo** – not even reworded by an AI. Findings in our own words in `docs/re/` (purpose, signature, address, layout); the implementation is always our own code.
3. **No binary patches of the EXE.** Everything goes through the plugin.
4. **Every feature can be switched off individually** in `RivellonRenewed.ini`. Invasive features (those that change game rules) are off by default – except a rule change that keeps the original balance against another default-on modernization (e.g. monsters seeing as far as the hero once he sees to the screen's edge); each such exception gets a line in `docs/decisions.md` with the reason.
5.–6. Rules for planned features: `local/rules.md` – read it when a task touches generated content or voices.
7. **Protect savegames:** back up saves before tests that write game state; test state-changing features with throwaway saves first.
8. **No hard-coded addresses** – signature scans; fixed addresses only as a documented fallback for the EXE verified by SHA-256.
9. **Ask instead of guessing:** for in-game tests, write clear instructions (what to do, what to observe) in `local/testing.md` and wait for the result. What was built on an assumption is documented as an assumption.
10. **Analyze the game's own files freely** – everything Larian ships in the game folder: `div.exe`, its DLLs (`slash*.dll`, `OsirisDLL.dll`, `DivDialogSystem.dll`, …) and data archives (`dat\*.cmp`, `static\`, …). Third-party parts are not analyzed – tools we add (dgVoodoo2, ASI loader) and libraries Larian bundled (Bink `binkw32.dll`, FMOD `fmod.dll`, `unrar.dll`); if analyzing one would help a lot, say so and why – the human decides. Extracted data and disassembly output go to the scratchpad only.
11. **Screenshots only of the game window, never of the desktop.** No game window (exited, not started, another program's dialog) → no screenshot, report it. Never open desktop-sized images from our own scripts. **Exception – the human's captures:** when the human says they took screenshots, open images in `%USERPROFILE%\Videos\Captures` from that test period, whatever their name (only the human's own captures land there), never copy them into the repo. **Exception – Steam Deck:** any screen may be captured there.
12. **Stay true to the original look:** new visible elements follow the game's original style; faithfulness takes precedence over a modern look. Colors the human names ("a red outline") mean the game's own colors, never an arbitrary one. For design decisions show the human variants side by side (images outside the repo) and let them choose.
13. **No system dependencies:** bundled resources (free-licensed fonts) and our own code instead of what an OS or runtime provides, so one build looks and behaves the same on Windows and Proton. Unavoidable system parts (DirectDraw, input) sit behind a thin hook layer, noted in `docs/re/`.
14. **Credit what we use from others:** code, data, tools, knowledge, ideas – also mere inspiration (another mod, a forum post, a video) – get one line in `docs/credits.md` (who, what, where, what it gave us) the moment it is used, so the README can credit it.

## Documentation rules

- **Public repo = what is real:** only implemented work and real research results go into git. Plans, phases, ideas, work in progress, open questions, pending test instructions and decisions about work not built yet live in `local/` (ignored by the main repo, own git, pushed to a private repo); when something is built, its facts move into the public docs. Public files never link into `local/` – only `CLAUDE.md` and skills name its files.
- **One place per fact:** every fact stands in exactly one file (table above); the others link to it.
- **Update instead of append:** change the existing statement, delete what is outdated. No history in the maintained docs – dates only in `CHANGELOG.md`, `docs/lessons.md`, `docs/test-results.md`; `docs/archive/` is never updated.
- **When shortening or moving text,** compare against the old version and report which numbers, addresses and dates are gone.
- `CLAUDE.md` stays under ~150 lines / ~12 KB: rules only, no findings, no status; procedures needed only at times go into a skill (`.claude/skills/`).

## Paths (dev PC, Windows 11)

| What | Path |
|---|---|
| Project root (everything below except the Steam folder) | `C:\dev\rivellon-renewed` |
| Original game (Steam, German, 1.0062A) | `C:\Program Files (x86)\Steam\steamapps\common\divine_divinity` – **read only, never modify** |
| Working copies (1.0062A + dgVoodoo2 2.87.6 (FR/RU: 2.87.5) + mod, 2560×1440, originals of changed configs as `*.orig`) | `C:\dev\rivellon-renewed\dd-test` (DE), `C:\dev\rivellon-renewed\dd-test-en` (EN), `C:\dev\rivellon-renewed\dd-test-fr` (FR), `C:\dev\rivellon-renewed\dd-test-ru` (RU, **own EXE 1.0061**) |
| **Play copy of the human** (1920×1080, coverage always on; feedback in `local/playtest-log.md`) | `C:\dev\rivellon-renewed\dd-play` – the human's **real saves**: no automated tests, never touch `savegames\`; mod updates only after asking, with a save backup first (`C:\dev\rivellon-renewed\backups\dd-play-savegames-<YYYYMMDD-HHMMSS>`) |
| Fresh Steam install (DE, before the first start), **never modify** – copy it for a fresh working copy | `C:\dev\rivellon-renewed\dd-steam-clean`; copy for setup tests: `C:\dev\rivellon-renewed\dd-test-fresh` |
| Reference copy 1.0034A (on hold, do not change) | `C:\dev\rivellon-renewed\dd-test-134` |
| Test saves (one per situation, `T-*`) | `C:\dev\rivellon-renewed\testsaves\de` – copy into a working copy's `savegames\`, never over the human's own saves |
| Downloads (verified, outside repo) | `C:\dev\rivellon-renewed\downloads` |
| Screenshots / fetched logs (never commit) | `C:\dev\rivellon-renewed\screenshots` (Deck: `deck\`) |
| Tools (Ghidra, x32dbg, MSVC, 7-Zip) | `docs/dev/workflow.md` (build), `docs/dev/research-tools.md` (analysis) |

## Working agreements

- Ask before installing software (winget) and before any change on the Steam Deck; show the commands first.
- **The Deck is usually off:** announce beforehand when a task needs it and wait until the human has switched it on – no connection attempts without that.
- **Real input (`SendInput`, `-Steps`, `-PressHotkeyAt`) only when the human has said the PC is free.**
- The repo is on GitHub: no private data in files or commits – `%USERPROFILE%` instead of the Windows user path, `<deck-ip>` instead of LAN addresses (real values in Claude's local memory); commits use the noreply address from `git config user.email`. Secret scan of the history before the repo goes public.
- Downloads only from official sources, verify SHA-256 against the published digest; scripts abort if no unique asset is found.
- The human keeps the decisions; Claude maintains `local/PLAN.md`, the docs and commits doc changes.
- **Git:** one branch per feature or fix, created before the first file is touched; merge into `main` with `--no-ff` after the test, then delete the branch.
- **Context handover:** after a finished phase, a larger sub-step or a long debugging session, suggest `/wrapup`, then `/clear`, then `/catchup` (optionally with the task, e.g. `/catchup v0.01 step 2`).

## Release

- **Before every release candidate and before the tag run `/release`** (dependency check, test coverage check, docs hygiene check, `.claude/skills/release/`).

## Workflow per feature

Investigate (first search `local/open-questions*.md` for the topic's `docs/re/` file) → **conflict check:** list the mechanics the feature touches, search `docs/re/` (column "Touches", English and German names) and the "Other sources" of `docs/re/README.md` for each, note conflicts and reused mechanics in the feature's plan item → **leads first:** before own RE (Ghidra, memory scans) look for leads in the "Other sources" – read only their published source (no disassembly of their binaries, rule 10), take only facts (address, pattern, layout), verify each in our EXE, never copy code, credit the lead in `docs/credits.md` at once → document in `docs/re/` → implement minimally behind a feature flag → test instructions in `local/testing.md` → expand and harden → commit. **Every phase is tested in `dd-test` (DE) and `dd-test-en` (EN)**; every graphics/overlay change on PC **and** Deck. Build and test commands: `docs/dev/workflow.md`.
