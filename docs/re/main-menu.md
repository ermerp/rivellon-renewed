# The main menu

When the main menu is on screen and whether a game runs. The mod uses both for the start banner and its buttons (`[Overlay] Status`, `MenuButtons`), code `src/game/mainmenu.*`. Addresses: Steam 1.0062A, GOG the same; 1.0061 in brackets.

- **Object:** class `CMainMenuScreen` (vtable `0x60EE44`), derived from `CFullScreen` (`0x60EA8C`). One object for the whole run, pointer at `[0x659F50]` (`[0x74906C]`). It is the main menu at the start and the one the Escape key opens in a game.
- **On screen:** byte `+0x2C`, set by the function that opens a full-screen window (`0x47A5C0`, called for the menu at the start from `0x40DDCD`, by Escape from `0x40CF64`), cleared when it closes (`0x47A680`). `+0x2D` asks for closing. Its windows (load list, credits, question) hang on `+0x38`, `+0x3C`, `+0x40`; the byte stays set while one is open.
- **Found by:** the function "is a full-screen window open?" (`0x47A6E0`, file `0x72EC0` in 1.0061), which reads the pointer; the same code in both editions, not in 1.0034A.
- **No game runs:** byte `+0x45`, set when the menu opens (`0x47E360`, at `0x47E44D`) if the field `+0x504` of the object at `[0x658C04]` (`[0x748F94]`) is 0, cleared when the menu closes (`0x47AE63`). So it is set in the menu at the start, also behind its windows, and not in the one Escape opens in a game. 1.0061 has other code there but the same field (file `0x73E7A`).
- **Not usable as a sign that a game begins:** `COsiris::Load` ([story-files.md](story-files.md)). The program loads the story of a new game itself while it starts, about half a second before the menu is on screen, and the first new game then loads none.
