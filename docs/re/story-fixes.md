# Story files and the story fixes

The quests run on rules of Larian's story engine Osiris (`OsirisDLL.dll`). All rules, facts and goals stand in one file, `story.000`. Versions of the story and what a load does with older saves: [patch-134.md](patch-134.md). The mod's code: `src/game/story.*` (reader), `src/features/storyfixes.*` (fixes).

## How the game loads and saves a story (1.0062A, `OsirisDLL.dll` 1.0062A)

- `main\startup\story.000` is the same file in the German, English, French and Russian install (SHA-256 `bbc55e6a343f…`), the DLL too (`7d5f9e81f4e8…`).
- A new game is a load of the folder `main\startup`, so one function loads every story: `0x516FF0`, called only from the save loader `0x502BF0`. It asks `COsiris::GetFileStoryVersion` for the version of the save and, where the settings key `quickstart` is set (always), of the installed story; then it calls `COsiris::Load` with the save's file, or, for an older save, `Load` (save), `PrepareMerge`, `Load` (installed story), `Merge`. With `patching 0` it only loads. No other code in `div.exe` uses `Load`.
- `COsiris::Load` (exported, `__thiscall`, path, returns success) opens the file by name, reads it to the end and closes it; the name is used for nothing else. It refuses a story of another version while one is loaded; `0x516FF0` calls `DeleteAllData` before, `PrepareMerge` after its work.
- `PrepareMerge` writes facts and goal states as text to `story_merge_f.dat` and `story_merge_g.dat` in the game folder, `Merge` reads them into the new story. Facts and states are carried over by name, not by number; a goal set to "completed" by the merge does not run its closing actions.
- `COsiris::Save` writes the rules as they are loaded, also those a fix has changed or added.
- `story.001` is a log of the last events and triggered rules (1 MB ring buffer, node numbers). The game only writes it and never reads it back, so nothing depends on it.

## File format (Osiris 1.4), as far as needed

- Header: one byte, description text up to a zero byte, major 1, minor 4, two bytes, 128 bytes story version, 4 bytes flags. From here on every text is stored XOR `0xAD` and ends with `0xAD`.
- Then, each with a count in front: names (persons, objects, places …), functions, nodes, adaptors, tables of facts, goals; last the global actions.
- **Value:** `0x30`, type, content. Types: 0 none, 1 integer, 2 float, 3 text, 4 person, 5 object, 6 dialog, 7 region, 8 location, 9 person class, 10 object class, 11 dialog event, 12 engine.
- **Function:** how many conditions and how many actions use it, its node, name, types of its values. Same name with another number of values = another function.
- **Nodes** are numbered from 1 in file order. Kinds: 1 fact, 2 event, 4 "and", 5 "and not", 6 comparison, 7 rule (3 and 8: queries). Facts and events hold wires (node, input, goal) to the conditions and rules behind them. Conditions hold the wire onward, the left and right input and their adaptors, and for each input the fact that feeds it. A rule holds its input, its actions and a list of variables; the compiler notes a value that may be anything as a variable without a name.
- **Adaptor:** the fixed values a condition demands, by column, and per column the variable or `0xFF`. One adaptor belongs to exactly one input. Saves written by the game pad the columns to at least five.
- **Action:** function name, values, "not", and the goal it completes; "goal completed" is an action without a name, with the number of its own goal.
- **Goal:** number, name, state (bit 0 completed, bit 1 not started), INIT and EXIT actions. Completing a goal runs EXIT and switches all its rules off.

## The mod's way

1. `COsiris::Load` is hooked by its exported name. Both files of a merge, new games and saves pass it.
2. The file is read and parsed completely. Every fix looks for its rule by goal name, conditions and actions, never by number, and compares all it relies on. Result per fix: needed, right already (patch 1.34 or a save of this mod), or not as expected – then this fix does nothing and the log has a warning.
3. Only the bytes of the faulty parts are replaced; all others stay. The result is parsed again and every fix must be found in it, otherwise nothing is used.
4. The game loads the result from a temporary copy (`%TEMP%`, else the mod's folder `RivellonRenewed\`; `RivellonRenewed-story-<process>.tmp`), which is deleted right after; copies left by a crash go at the next start. If no copy can be written or `Load` refuses it, the game loads its own file. Game files and saves are never written.

Reading, correcting and checking a 4 MB story takes 11–19 ms, the load itself about 200 ms (dev PC).

## The six faults

Compared with patch 1.34, whose rules the fixes follow.

| Key in `[Fixes]` | Goal | Fault | Change |
|---|---|---|---|
| `StoryDemonOfLies` | `FD Demon Of Lies` | the rule that ends the game wants the hero as the demon's killer | any killer; "hero not dead" stays (1.34 instead notes whether the hero was killed first) |
| `StoryBrokenWheel` | `Pedro_Sewers` | Pedro's scene starts with `caravan_player_knows_fate_of_caravan_members`, his dialog needs `caravan_has_clue2` | the scene waits for `caravan_has_clue2` |
| `StoryWeather` | `Talking Tree` | the weather stops only when the hero leaves the region; the tree's death completes the goal while he is inside | `StopStoryWeather` when the goal ends |
| `StoryTownCrier` | `Dwarven_Towncrier` | the goal stays open after scene 95, leaving Glenborus starts it again after a while | the scene completes the goal |
| `StoryRalphCamera` | `Ralph` | scene 135 ends without `ShiftToNpc(NPC_Hero)`, which gives back camera, interface and movement | the call is added |
| `StoryMerchantsGuild` | `Malcolm`, `Merchants_Guild` | the gold is checked on `PreStartDialog` with one value, the game raises it with two; the fee is taken at every talk with Malcolm as a member while Maria lives | a rule for the form with two values; the fee only while the mark "paid" (name as in 1.34) is not set – one new condition, one new rule, three adaptors at the end of their lists |

## Checked without the game

A small 32-bit program (not in the repo) loads stories with the game's own `OsirisDLL.dll`, stands in for the functions of `div.exe` and sends events:

- `Load` accepts the corrected installed story and the corrected test save; `Save` writes back the same nodes, wires, adaptors, facts and goals. Loaded without the mod, such a save works and stays as it is.
- Comparison with a reader of its own in Python: only the rules above differ, the same in the installed story and the test save. The story of 1.34 and 51 saves of a game patched to 1.34 are recognised as right already.
- Each fault appears with the original story and is gone with the corrected one, in saves taken through the merge; for the guild also in a new game and after save and load.

**Not tested in the game yet.**

## Limits

- What has already gone wrong in a running game stays: Pedro attacked or dead, a storm of a dead talking tree, the demon dead without an ending.
- A completed goal switches off all its rules: after the town crier's scene, the rule that removes the crier and his listeners once the axe of stone is back no longer runs. 1.34 behaves the same.
- A save keeps the rules it was saved with. Setting a key to 0 later does not bring the fault back there.
- Not covered: faults in dialogs and regions (other files), and rules that have already run at the start of a game.
