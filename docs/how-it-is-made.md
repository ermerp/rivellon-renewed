← [Documentation](README.md)

# How this mod is made

## Who does what

Rivellon Renewed is developed with the help of an AI assistant, Claude Code (Anthropic). The assistant does most of the reverse engineering of the game's EXE, writes most of the code and the documentation, and runs automated tests.

A human oversees the process, decides what the mod does and how it looks, and approves every release. The reasons are written down in [decisions](decisions.md); what was tried and dropped is in [rejected approaches](rejected.md).

## The rules that matter most

- **No game files.** The repository and the download contain no files of the game. You need your own copy.
- **The game's code is never copied.** Findings are written down in our own words in the [reverse-engineering notes](re/README.md), without decompiled code. The mod is our own code.
- **The EXE stays as it is.** The mod is a plugin that loads with the game and changes it in memory only.
- **Every feature can be switched off** in `RivellonRenewed.ini`. Changes to the game's rules are off by default, unless they keep the original balance next to another change; an example is that enemies notice the hero from farther away because he sees farther. Bug fixes are on by default.
- **True to the original look.** New visible elements follow the style of the game.
- **Credit.** Everything we use from others has a line in [credits and sources](credits.md).

## Tests

- **Unit tests** check the mod's own logic without the game. A release is only built when they pass.
- **Automated runs** start the game, send real input and take pictures or read the log, on Windows in German and English and on the Steam Deck.
- **Tests in play** by the human, for what a script cannot judge: how something looks and feels.

The bug fixes were tested by the AI assistant in automated runs, one by one and partly from prepared saves, not by a human playing through the game.

Not every change goes through all three. The [test results](test-results.md) list each test with its setup and outcome, also when a bug could not be reproduced.

## Releases

- The program and the zip are built by a script from a committed state of the source, checked with Windows Defender and published with its SHA-256.
- The same commit, built in the same folder with the same tools, gives the same zip byte for byte.
- Third-party components are pinned to a version. The release script checks the SHA-256 of what it downloads, the setup that of the dgVoodoo2 files it installs.

How to build it yourself: [Building](dev/building.md).
