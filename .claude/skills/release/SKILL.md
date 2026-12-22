---
name: release
description: Checks before a Rivellon Renewed release or release candidate – third-party dependency check (plus a dev tool report), test coverage check and docs hygiene check, each as a report to the human. Use when a release, release candidate, tag or GitHub release is being prepared.
---

# Release checks

Run all three checks before every release candidate goes to the human and again before the tag. Report in German; change nothing silently – the human decides on every proposal.

## Release path

1. Candidate: `New-Release.ps1 -Suffix rc<n>` (`docs/dev/workflow.md`), its files into `dd-test`/`-en`, `local/Run-ReleaseCheck.ps1` (DE and EN, every 2560×1440 sequence in borderless full screen incl. one new-game start).
2. Release test on a clean install on the PC (`dd-test-fresh` from `dd-steam-clean`) and the Deck: install following only `docs/install-windows.md` / `docs/install-steam-deck.md`, play with a checklist of every feature (`local/testing.md`), uninstall following the same page (game runs original again). **Who installs:** if the install steps there changed only in versions since the last release, Claude installs and uninstalls exactly by them (setup choices through its menu) and checks the files against the clean copy; the human does only the in-game test. If the steps changed in substance (new step, new file, other order), the human installs and uninstalls – Claude does not help, every stumble is a bug in these pages. Passed when installation needs no help and no settings and the play test finds no defect.
3. `CHANGELOG.md` "Unreleased" → `## v<version> – <date>` as full release notes (features, known issues); pages for players brought to the new version: `docs/versions/v<version>.md` without its "not released yet" mark and its settings moved to `docs/configuration.md` (a check against the INI: no key missing), `README.md` ("New in", the former version to the highlights), the version in the banner texts of the installation pages and `docs/help.md`, the links in `docs/README.md`; commit; final zip from that commit (`New-Release.ps1`, default `build\dist`); the three checks below; secret scan of the history; `main` pushed.
4. `tools/release/Publish-Release.ps1 -Version <version>` – tag, GitHub release (`docs/dev/workflow.md`).

## 1. Dependency check

For every third-party component we use (`THIRD-PARTY-NOTICES.md`: dgVoodoo2, Ultimate ASI Loader, MinHook, stb_truetype, fonts):

- Look for a newer version, official sources only (the project's GitHub releases or repository).
- If there is one: download it to `C:\dev\rivellon-renewed\downloads`, verify its SHA-256 against the published digest, test the candidate with it (DE and EN; graphics on PC and Deck). Fonts: the human compares the texts in game – metrics can shift.
- Tests pass → pin the new version (version + SHA-256 where it is pinned: `setup/setup.ps1`, the release script, `docs/re/environment.md`, `THIRD-PARTY-NOTICES.md`).
- Tests fail → keep the old version, one line with the reason in `docs/rejected.md`.

**Dev tools (report only):** for every tool in the table of `docs/re/environment.md` (compiler, CMake, Python, Ghidra, debuggers, `gh`, 7-Zip, video tools, …) look up the newest version from its official source and list installed vs. newest. Updating a dev tool needs no player test: read the new version's requirements first (runtime such as a JDK, minimum OS or compiler) and show the command (winget or download with SHA-256), install only after the human's OK, check with `Get-Command` that the PATH resolves the new binary and run a short smoke test, then update the version in `docs/re/environment.md` (and in `docs/dev/` where a path holds the version). After an MSVC or CMake update, build the same commit twice and check the two zips are still byte-identical (reproducible builds, `docs/dev/workflow.md`) – if not, say so before the release.

## 2. Test coverage check

No game start – a comparison of the docs and test files. For every feature in `docs/versions/` and every setting in `docs/configuration.md`:

- Which test covers it: unit test (`tests/`), automated sequence (`docs/dev/test-sequences.md`, run by `local/Run-ReleaseCheck.ps1`), or only the human's checklist (`local/testing.md`). Name features without any test and propose one (or say why manual is enough).
- Is the test still current: sequences, coordinates and INI keys match the code and the default `RivellonRenewed.ini`; tests of removed or changed behavior are named for deletion or update.
- Platforms: Windows DE and EN, Deck – name a feature tested on only one where it matters (graphics, input).

## 3. Docs hygiene check

(a) Are the rules in `CLAUDE.md` and its documentation rules still current and useful? Name outdated or never-applied rules.

(b) Are they kept?
- File sizes: doc files (`.md`) ≤ 15 KB except `docs/archive/`; `CLAUDE.md` within its limit.
- Every fact in one place only, no dead links.
- `local/PLAN.md` status current; nothing planned or unfinished in the public files (CLAUDE.md, documentation rules).
- `CHANGELOG.md` "Unreleased" complete as release notes; the next version's page in `docs/versions/` matches what is built; all other pages for players match the version to be released (between releases: the latest one).
- `docs/decisions.md` / `docs/rejected.md` without contradictions to the code.
- `local/open-questions-re.md`: name the entries the next phase (`local/roadmap.md`) needs.

Result: one report with proposals to the human.
