# Move scripts of persons, and the guard who crashes the game

Read in the code (1.0062A), seen in the game with the probe (`script`, `files` and the log lines `SCRIPT`, `FILE`, `tools/probe/scripts.h`).

## The scripts

- **Fields of an agent:** script `+0x2B4` (pointer to 16-bit words), length in words `+0x2B8`, position `+0x2BA`, position after the end `+0x2BC`; number `+0x214`, name `+0x21C`. All of it is saved with the agent.
- **Command lengths:** table of words at `0x64A7B0`, commands 1 to 122. There is no check of the command: a higher number reads whatever data follows the table.
- **The walker** (`0x4329A0`, thiscall, for every active agent, called from `0x422701`) runs the command at the position. A number it does not know is skipped by its "length" from the table.
- **Inserting and removing a command** (`0x42FBA0`, `0x42FAA0`, reached only through `0x42B2F0`, command 108) shifts the jump targets along; no fault found there.
- **Jumps** are commands 16, 17 and 109, each with the target word behind it.

## The guard

- **Fault in the data:** the scripts of "Verdistis Patrol1" (agent 496) and "Verdistis Patrol4" (499) have three jumps each to word 6. Word 6 is the parameter of the command at word 5; the place meant is word 9, where the guard waits. The same data is in all versions (German, English, French, Russian, 1.34).
- **Larian's correction in 1.0062A** (`0x42F8F0`, run for each agent right after it was read, only caller `0x42EEB7`): for these two agents, by number and name, jumps to 6 become jumps to 9, a position outside the script becomes 9 and a restart outside becomes 3. **A guard already standing at word 6 is not covered**: 6 is inside the script.
- **Where word 6 comes from:** 1.34 has no such correction. There the data behind the table happens to hold a 0 for the number at word 6 of guard 499, so he stays there, harmless, and is saved like that. In the 51 saves of a patched game he stands there in all 28 from 024 on (Verdistis visited); guard 496 never does: the number at his word 6 leads behind the end of his script, so he starts over, in 1.34 as in 1.0062A. In 17 saves made with 1.0062A both scripts are corrected and nobody stands at 6.
- **The crash:** in 1.0062A the same number gives a length of 0xB2F0 (−19,728), so the position becomes −19,722, and the walker reads 39 KB before the script at every tick. What follows depends only on what lies there:
  - not mapped: `C0000005` at `0x4329F0` or a little later in the walker (`0x433740`);
  - mapped, with a number that happens to be a command: it is run with garbage. Seen once: "Can't find alignment with id 65542 for npc Verdistis Patrol4" in `error.txt`, the game's fatal error, which ends in the crash in `slash1.dll` (`+0x1E90`, [load-leak.md](load-leak.md));
  - mapped and nothing known: the guard stands still, nothing is seen.
- **When:** right after every load of such a save, wherever the hero is; the guard's script runs on any map. The first loads of a session mostly go well.

## The mod's fix

`[Fixes] VerdistisPatrol` (`src/features/patrol.cpp`): right after the game's correction a guard of these two who stands in the middle of a command is set to word 9, the same for the restart position. Only with the number, the name and the corrected script; every other agent is left alone. A corrected guard is saved corrected.

## Not the cause: `LoadFileLeak`

The crash was first seen with `LoadFileLeak=1` only. That was chance: the memory layout decides whether the read fails.

Windows, English game, saves of a patched game, the same order of loads in all long sessions; "affected" = loads of a save with the guard at word 6:

| Setting | Sessions | Loads | Affected | Guard ran wild | Crashes |
|---|---|---|---|---|---|
| `LoadFileLeak=1`, no patrol fix | 2 | 11, 25 | 18 | 18 | 1 (load 11) |
| `LoadFileLeak=0`, no patrol fix | 3 | 5, 10, 25 | 20 | 20 | 2 (load 5; load 10 with the message in `error.txt`) |
| without the mod | 1 | 25 | 13 | 13 | 0 |
| both fixes, English | 7 | 4 x 25, 23, 10, 1 | 86 | 0 | 0 |
| both fixes, German | 2 | 25, 25 | 26 | 0 | 0 |

Before the probe could watch the scripts, 5 of 5 sessions with `LoadFileLeak=1` had crashed and none of three others (15 loads with 0; 10 and 15 without the mod).

- **The fix:** the guard stands at word 9 with corrected jumps, also in a new save and after loading it. All 28 affected saves were loaded once at least.
- **Streams** (`_flushall`): 72, 82, 92, 102, 112 after 5 to 25 loads with `LoadFileLeak=0` and without the mod, constantly 62 with 1.

- **Closing the `.key` file is right:** every close was logged with stream and caller: each stream is closed once by the mod, no stream is used after its close, and none is given out twice.
- **The game itself closes files twice** (`0x4EB15A`, `0x4EB16A`: the hero's `.bic` and `.idc`; `0x46B632`: `quickinfo.000`), the same with and without the mod. The second close came before the stream was given out again in all cases seen, so it did nothing.

## Two more wrong jumps, harmless

"Gero" (agent 43) and "Grischa" (605) have jumps into the middle of a command too (word 7 and word 8). The word there is 0, a "command" of length 0, so they only stand still until the story sends them on. Not changed.

## Limits

- **Russian EXE (1.0061):** same correction, but it gets the agent in another register, so the signature does not match and the mod leaves it alone (log warning). The number behind its table is 0x12F0; whether it crashes there was not tried.
- Whether other persons have such scripts was checked for all agents of the saves loaded in the tests, not for every state of the game.
