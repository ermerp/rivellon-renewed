# Test results

One line per finished test, newest first. `-W` = Windows, `-D` = Steam Deck. This page holds the tests since the last release; with each release its tests move to a page of their own:

| Version | Tests | Page |
|---|---|---|
| v0.03 | T1.66 to T1.90 | [results](archive/test-results-v0.03.md) |
| v0.02 | T1.44, T1.46 to T1.65 | [results](archive/test-results-v0.02.md) |
| v0.01, first sight measurements | up to T1.43, T1.45 | [results](archive/test-results-2026-10.md), [full protocols up to T1.27](archive/testing-2026-10.md) |

## Since v0.03

| ID | What | Where | Result | Date |
|---|---|---|---|---|
| T1.94-W | Sharp picture at 150 % display scaling (`[Display] DpiAware`): main menu with key 0 and 1 (automated), a new game with key 1 (human: sharpness, clicks, Alt+Tab) | `dd-test-fresh` (DE), no compatibility flag, dgVoodoo2 2.87.8, game 1920×1080 on 2560×1440 | passed: with 1 the menu is the same as at 100 % (6 of 57,600 sampled pixels differ), with 0 the game paints only about 1707×960 real pixels, which Windows enlarges; dgVoodoo2 2.87.6 made the window 3840×2160 there, 2.87.8 fits it to the screen | 2026-12-26 |
| T1.93-W | dgVoodoo2 2.87.8 installed from the zip: start to the main menu (automated, no input), a new game (human) | `dd-test` (DE), `dd-test-en` (EN), `dd-test-fresh` (DE, never set up by hand; also with 2.87.6 to compare), display scaling 100 % | passed: full-screen window 2560×1440, menu as before, no warning in the logs; 2.87.6 and 2.87.8 differ in 4 pixels. The world was black at the start of the human's first new game (known issue) | 2026-12-26 |
| T1.92-D | v0.03 with the files of GOG's English and Russian edition laid over the Steam folder (automated over SSH): 18 saves compared with the same saves on Steam's files, new game, dialogs, inventory, diary, skills, letter, saving and loading, 20 loads in one sitting (Russian 17); Merchants Guild and Timmy in play, with the probe also the Broken Wheel | Steam Deck, 1280×800, Game Mode; `.asi` `C0727DD5` | **English passed** with the default INI, story, dialog and region fixes as with Steam's files; **Russian passed with `[Features] FontHook=0`** (default: garbled letters), Elven Sight's and Ranger sight's texts partly German. Starting saves prepared with the probe; Broken Wheel only with Steam's `div.exe` and GOG's other files. Not tested: Windows, a real GOG installation, GOG's German and French editions, voices by ear, combat | 2026-12-26 |
| T1.91-D | Russian data with the Russian program 1.0061, with the international 1.0062A, and with 1.0062A and v0.03 (automated over SSH): menus, options, new game, dialogs, inventory, diary, skills, saving and loading, text areas compared pixel by pixel | Steam Deck, 1280×800, Game Mode; `.asi` `C0727DD5` | **passed for the program** – the same picture as in the original, saves of 1.0061 load, no crash; **two faults of the mod:** default fonts garbled, Elven Sight's text in German ([game-version.md](re/game-version.md)). Not tested: voices by ear, books, trade, combat, movies | 2026-12-23 |
