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
