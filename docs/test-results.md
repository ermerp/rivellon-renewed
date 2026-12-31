# Test results

One line per finished test, newest first. `-W` = Windows, `-D` = Steam Deck. This page holds the tests since the last release; with each release its tests move to a page of their own:

| Version | Tests | Page |
|---|---|---|
| v0.04 | T1.91 to T1.168 | [results](archive/test-results-v0.04.md) |
| v0.03 | T1.66 to T1.90 | [results](archive/test-results-v0.03.md) |
| v0.02 | T1.44, T1.46 to T1.65 | [results](archive/test-results-v0.02.md) |
| v0.01, first sight measurements | up to T1.43, T1.45 | [results](archive/test-results-2026-10.md), [full protocols up to T1.27](archive/testing-2026-10.md) |

## Since v0.04

| ID | Test | Setup | Result | Date |
|---|---|---|---|---|
| T1.169-W | Game folder with Cyrillic letters on a German Windows: setup from the v0.04 zip, start to the main menu with v0.04 and with the fix (automated, no input) | copy of `dd-test-first` (DE), dgVoodoo2 2.87.8, 2560×1440 | setup passed. v0.04: the game ends after 6 s at most (`0xC0000005`), no log. **With the fix passed:** main menu, INI read, fonts loaded, savegames copied, no warning; loading and playing not tried | 2026-12-31 |
| T1.170-D | Bees' garden: a skeleton summoned by the hero strikes the last blow against Ragon, `StoryBeesGarden` 0 and 1 (automated) | Deck, DE, v0.04; Summon Skeleton raised to its last step, hero immortal and set to the exit, Ragon's life lowered to 12, all by the probe | key 0: stuck, 2 of 2 (no Lysandra, no key 178); the hero as killer: fine, 1 of 1. **Key 1 passed,** 2 of 2, once played on until Antx joins the council (quest 85). The two stuck saves recover with key 1 after walking out of the exit region and back, not by loading alone. No crash, no warning | 2026-12-31 |
| T1.171-D | Update notice in the game and `RivellonRenewed.exe` in Game Mode (automated; the Deck's buttons as the keys its layout sends) | Deck, DE, build of the branch that calls itself 0.03, so v0.04 counts as new | **passed:** notice below the banner, both gone after a click elsewhere; a click on the notice ends the game cleanly (no question about a crash at the next start) and shows the program in the game's place, no Desktop Mode. A, B, Y, directional pad, L1, R1 work; "Play" starts the game with the mod, no warning in the log. "New version" opens the release page in Steam's browser. Not tested: pressing the real buttons, a keyboard or mouse plugged in | 2026-12-31 |
| T1.172-W | `RivellonRenewed.exe` downloads and installs a new version, copies the saves first (automated, own window only) | throwaway game folder, server on the same PC, builds 0.03 → 0.04 | **passed:** update to the installed page, settings kept, download folder removed; wrong SHA-256 and cancelling change nothing; a save another program holds: page "Saves not copied", nothing installed, "Try again" works; copy of 700 MB with its page visible all the time; game folder with a backslash at the end. Faults found and fixed on the way: pages not repainted during the copy, no copy with a backslash at the end | 2026-12-31 |
| T1.173-D | The same in Game Mode, and a real mouse beside the Deck's trackpad (automated) | Deck, DE, builds 0.03 → 0.04, server on the Deck | **passed:** notice → program → update → "Play" starts the new version, no warning in the log. A mouse gives key caps and the pointer, the trackpad keeps the Deck's buttons and no pointer. The download from GitHub itself is untested until a release carries the program | 2026-12-31 |
| T1.174-D | All four movies with `FullScreenMovies` 1 (automated; story movies started by the probe) | Deck, DE, 1280×800, save `T-Nebel` | **passed:** `larian`, `kz`, `scene1`, `scene2` fill the height, undistorted, no banner over them, right length, back in the game afterwards; `kz` skipped with Esc; no warning. "Play intro" in the menu: with 1 no mode switch, with 0 the game switches to 640×480 itself. Windows, where the desktop could flash, not tested yet | 2026-12-31 |
