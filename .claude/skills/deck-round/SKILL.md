---
name: deck-round
description: Opens and closes a test round on the Steam Deck so that the Deck is left exactly as it was (hash list, copy, mod moved away or probe added, restore with check). Use for every bug test or measurement on the Deck, with or without the mod, and to restore the Deck after a test agent was stopped.
---

# Test round on the Steam Deck

Rules stay in `CLAUDE.md` (the Deck is usually off: ask first; show changes before making them). Address: local memory. Driving the game (`start`, `steps`, probe commands): `docs/dev/steam-deck.md`.

Script: `.claude/skills/deck-round/scripts/deck-round.sh <user@host> …`, from Git Bash.

1. **Before:** `status`. A round still open or a running game comes from an earlier test: end that first.
2. **Begin:** `begin [--no-mod] [--probe]`. Without the mod also check in the probe's log or the process's module list that it is really not loaded. Test saves: `deck.sh <user@host> testsaves …` after `begin`, so that `end` removes them again.
3. **Test.** Write interim results to a file on the PC after every sub-test, so an interruption loses nothing. Judge a crash only by evidence (probe line `CRASH`, process gone), and count loads from the log, not from memory.
4. **End, also after an abort or a stopped agent:** `end [--close-game] [<local dir>]`. Done only when it prints "All … files as before"; "NOT RESTORED" must be solved before the Deck is handed back.
5. **Report:** what was tested, counts, crash address, restored yes/no. The moved test saves stay in `~/rr-round-<time>/new` on the Deck; say so, the human decides about deleting them.

An agent that runs a round gets steps 1–5 in its task, and the main session runs `status` after it ends.
