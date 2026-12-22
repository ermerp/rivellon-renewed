# Files left open by every load (crash after about a hundred loads)

Read in the code (1.0062A) and measured on the Deck (T1.75-D). The game never closes the hero's animation table, so loading often enough in one sitting ends in a crash.

- **What stays open:** each load adds two open `static\heroes\<hero>.key` and one `localizations\<language>\<gender>\dialogtxt.dat`, the same with and without the mod.
- **Cause (`.key`):** the reader of the animation table, `0x50A840` (thiscall, file path; only caller `0x42C997` in `0x42C8E0`, which builds the path from `%s.key`), opens the file with `fopen` and has no `fclose` on any way out. A load runs it twice for the hero.
- **The limit:** at startup the game sets 256 open streams itself (`_setmaxstdio`, call at `0x4A00F6`). When they are used up, the next `fopen` fails. Two per load make that about 100 to 120 loads in one sitting, fewer if other files are open.
- **The crash is only the consequence:** `C0000005` in `slash1.dll` at `+0x1E90` (`02EA1E90` on the Deck), reached from `0x557D86` (call through the renderer table, video mode 800×600). The renderer's list of video modes is already freed (`0x10002460` clears the pointer `0x1005A04C` but not the count `0x1005A048`), and the mode search still walks it. That the failed `fopen` leads there through the game's fatal error path is an assumption: the calls in between were not traced, `error.txt` stays empty.
- **`dialogtxt.dat`:** `DivDialogSystem.dll` keeps it open on purpose to read texts later (loader `0x100031C0`), but a new load creates a new object without closing the old file. The DLL has its own C runtime, so these do not count towards the 256.
- **Not checked:** Windows (same EXE and same runtime call, so the same is expected), 1.34, other ways to reach `0x42C8E0` (it has eight callers, among them hero creation).
