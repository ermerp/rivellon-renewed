# Story files: loading, saving, format

How the game handles `story.000`, the file with all quest rules, and its format as far as the mod needs it. The faults in it and the mod's corrections: [story-fixes.md](story-fixes.md). Versions of the story: [patch-134.md](patch-134.md).

## How the game loads and saves a story (1.0062A, `OsirisDLL.dll` 1.0062A)

- `main\startup\story.000` is the same file in the German, English, French and Russian install (SHA-256 `bbc55e6a343f…`), the DLL too (`7d5f9e81f4e8…`).
- A new game is a load of the folder `main\startup` (the program does it once while it starts, and the first new game uses that one), so one function loads every story: `0x516FF0`, called only from the save loader `0x502BF0`. It asks `COsiris::GetFileStoryVersion` for the version of the save and, where the settings key `quickstart` is set (always), of the installed story; then it calls `COsiris::Load` with the save's file, or, for an older save, `Load` (save), `PrepareMerge`, `Load` (installed story), `Merge`. With `patching 0` it only loads. No other code in `div.exe` uses `Load`.
- `COsiris::Load` (exported, `__thiscall`, path, returns success) opens the file by name, reads it to the end and closes it; the name is used for nothing else. It refuses a story of another version while one is loaded; `0x516FF0` calls `DeleteAllData` before, `PrepareMerge` after its work.
- `PrepareMerge` writes facts and goal states as text to `story_merge_f.dat` and `story_merge_g.dat` in the game folder, `Merge` reads them into the new story. Facts and states are carried over by name, not by number; a goal set to "completed" by the merge does not run its closing actions.
- `COsiris::Save` writes the rules as they are loaded, also those a fix has changed or added.
- After every load, also that of a new game, the game sends the event `StoryStarts` (engine, 1). Events wait in a queue and reach the rules later than the call that caused them.
- `story.001` is a log of the last events and triggered rules (1 MB ring buffer, node numbers). The game only writes it and never reads it back, so nothing depends on it.

## File format (Osiris 1.4), as far as needed

- Header: one byte, description text up to a zero byte, major 1, minor 4, two bytes, 128 bytes story version, 4 bytes flags. From here on every text is stored XOR `0xAD` and ends with `0xAD`.
- Then, each with a count in front: names (persons, objects, places …), functions, nodes, adaptors, tables of facts, goals; last the global actions.
- **Value:** `0x30`, type, content. Types: 0 none, 1 integer, 2 float, 3 text, 4 person, 5 object, 6 dialog, 7 region, 8 location, 9 person class, 10 object class, 11 dialog event, 12 engine.
- **Function:** how many conditions and how many actions use it, its node, name, types of its values. Same name with another number of values = another function.
- **Nodes** are numbered from 1 in file order. Kinds: 1 fact, 2 event, 4 "and", 5 "and not", 6 comparison, 7 rule (3 and 8: queries). Facts and events hold wires (node, input, goal) to the conditions and rules behind them. Conditions hold the wire onward, the left and right input and their adaptors, and for each input the fact that feeds it. A rule holds its input, its actions and a list of variables; the compiler notes a value that may be anything as a variable without a name.
- **The fact that feeds an input** (node, wire, distance): the nearest one on that side, of equals the left one; none on the left side when the rule starts with an event.
- **Facts start rules, events do too – with a difference:** a rule that starts with a fact and asks for "not B" runs again whenever B is taken away. A rule that starts with an event runs only with the event.
- **Adaptor:** the fixed values a condition demands, by column, and per column the variable or `0xFF`. One adaptor belongs to exactly one input. Saves written by the game pad the columns to at least five.
- **Action:** function name, values, "not", and the goal it completes; "goal completed" is an action without a name, with the number of its own goal.
- **Goal:** number, name, state (bit 0 completed, bit 1 not started), INIT and EXIT actions. Completing a goal runs EXIT and switches all its rules off.
