# Verified input sequences

Input for `Start-GameTest.ps1 -Steps` (Windows) and `deck.sh … steps` (Deck) – real input, so **only when the human has said the PC is free**. Coordinates are fractions of the game window's client area. Script options: [workflow.md](workflow.md).

## Driving the game by keyboard

- Every game menu (main menu, load/save list, …) works with arrow up/down plus Enter, so a save can be loaded without the mouse.
- After the start the game reacts to nothing until the mouse has been moved once – move the mouse over the game window first.
- The highlighted menu entry at the start is not reliable (a lost first key once started a new game instead of the load dialog) – first `key Up 9` (the menus do not wrap, so this always lands on the top entry), then count down.
- "New game" needs a mouse click on a character in character creation; keys alone do not get past it.
- **First start of a never-started copy:** the whole intro plays (~90 s) before the main menu; a click or key during a movie only skips that movie. Without the mod the game runs at 1024×768 (`config.div`), where the main menu reaches down to the bottom – `mouse 0.5 0.9` lands on "Beenden"; there "Neu" is at (0.5, 0.501), the rightmost character (archer) at (0.903, 0.443), ✓ at (0.942, 0.938).
- Text fields (save name) take keys only after a click into them. Save under a name that does not exist yet: an existing one brings a question, and the following steps go astray. The load dialog's name field takes typed letters, but they do nothing (as in the original) – edit keys and key repeat are tested in the save dialog.
- **No clicks in the bottom part of the window with `-Windowed`:** the game window with its title bar is 2562×1474 – taller than the 1440 screen – and the taskbar lies over its bottom edge; a click on the game's icon bar (y ≈ 0.96) opened the Start menu. Use the game's keys instead (`keylist.txt` in the copy lists them, e.g. **Q** = diary/quests, **I** = inventory, **M** = map, **T** = status). In full screen (the default) no taskbar covers the window; clicks on the icon bar are not yet tried there.
- Waiting times (DE): the main menu takes input about 10 s after the start (`-NoIntro`), a loaded save about 12 s after Enter – verified by the diary run; the tables below still have the older, longer waits. On the laptop since 2026-12 a save is loaded within 7 s of Enter and saving takes 3 s (T1.69-W). The first frame comes about 8.5 s after the game window appears.
- Test saves: `C:\dev\rivellon-renewed\testsaves\de\`, one per situation (`T-Brief-Buch-Inventar`, `T-Dialog-links`, `T-Händler-links`, `T-Nebel`, `T-draussen`, `T-Trank-F2` = wounded hero with a healing potion on quick slot F2, `T-Gegner-Distanz-LBogen-RMagie` = dungeon with one skeleton, bow on left click, spell on right, `T-Abend`/`T-Nacht` = village outside in the evening / at night, `T-Wand` = hero at a dungeon's north wall, `T-Position-Tauschen` = Wizard with the swap on the right button and a friendly orc at the left edge of a 2560-px screen (off screen at 1280 px), `T-Licht-Mauer` = hero just north of a dungeon wall, the room south of it lit only without "3D shadows", `tskclean` = bow with Ranger sight and Antimagic worn, base sight 13, base resistances 5). Copy them into the copy's `savegames\`, never over the human's own saves. The load list is sorted by each save folder's newest file, newest first, so the copies differ and every new save (also a quicksave) shifts the positions – pick a save with the runner step `'save <name>'` in the open load list instead of counted `key Down` steps; check with a `shot` after it.
- **The copy without the mod** (`dd-test-first`) at another resolution: set it only in `config.div` and only to a mode the monitor offers – an unknown size (2560×1408) makes `div.exe` exit at once. At 2560×1440 the main menu sits small in the middle and `mouse 0.5 0.5` lands on "New" – use `mouse 0.5 0.9` as in the table below; at 1280×720 the same keys loaded another save – check the first shot before trusting a run.
- Right after a save is loaded the game draws no per-frame lights (the hero's light circle is missing) until the hero moves – click once to walk (`'click 0.42 0.47','wait 5'`) before judging lighting.
- Reading windows (inventory, letter, book) open at places stored in the save: in `T-Brief-Buch-Inventar` the DE letter opens right of the inventory, the EN (and FR) letter top left – a click meant for one language's letter walks the hero out in the other. Closing the letter leaves the inventory open (another `key I` would close it).

## Windows, 2560×1440 (DE and EN, `-NoIntro`)

Every row verified in borderless full screen, DE and EN (2026-10-30, rc1 build; book 2 not run); the client area is 2560×1440 windowed too, so the coordinates hold for `-Windowed`. The in-game menu starts at "Continue", "Save" is the 4th entry.

| Goal | `-Steps` |
|---|---|
| Load dialog | `'wait 17','mouse 0.5 0.9','wait 1','key Up 9','key Down','key Enter','wait 3'` |
| … then load the newest save | `'key Enter','wait 25'` |
| … then the save dialog, name field focused | `'key Esc','wait 2','mouse 0.5 0.9','wait 1','key Up 9','key Down 3','key Enter','wait 2','click 0.508 0.6056'` |
| … save under a new name (field focused as above; letters come out lower case) | `'key End','key Back 45','type <name>','key Enter','wait 8'` |
| Load a save from within the game (the ✓ of the question needs a click) | `'key Esc','wait 2','mouse 0.5 0.9','wait 1','key Up 9','key Down 2','key Enter','wait 3','save <name>','wait 1','key Enter','wait 2','click 0.4875 0.5133','wait 18'` |
| Equipment window and inventory (`tskclean`), take the bow off / put it on again (needs dragging, clicks do nothing) | `'click 0.5477 0.986','wait 2','key I','wait 1'`, then `'drag 0.0512 0.132 0.28 0.39'` / `'drag 0.2845 0.4005 0.0512 0.132'`; both windows keep their open state in the save, so the same steps close them in a save made with them open |
| Leave the save dialog without saving | open it without the click into the name field, then `'key Esc','wait 2'`; with the focus in the field `key Esc` does not leave the dialog |
| Main menu after the load dialog was closed with `key Esc` | the arrow keys do nothing then: `'click 0.5 0.507'` = "New"; in the in-game menu `'click 0.5 0.471'` = "Continue" |
| Letter and books (`T-Brief-Buch-Inventar`, after loading it): inventory, chest tab "Miscellaneous", then letter / book 1 / book 2 | `'key I','wait 2','click 0.3402 0.2986','wait 1'`, then `'click 0.2508 0.3354'` / `'click 0.2727 0.3340'` / `'click 0.2934 0.3368'` |
| … letter next page / close | DE `'click 0.4551 0.4847'` / `'click 0.4039 0.4854'`; EN `'click 0.2738 0.3833'` / `'click 0.2230 0.3847'` (then book 1 without `key I`) |
| Diary (quests page) of the newest save (DE) | `'wait 10','mouse 0.5 0.8','wait 1','key Up 9','key Down','key Enter','wait 3','key Enter','wait 12','mouse 0.5 0.5','wait 1','key Q','wait 3','shot diary'` |
| New game (character creation, then the first room) | `'wait 17','mouse 0.5 0.9','wait 1','key Up 9','key Enter','wait 6','click 0.474 0.466','wait 2','click 0.680 0.733'` (3rd character, then ✓; the first room is visible after about 3 s) |
| NPC dialog (`T-Dialog-links` – from the main menu; reloading in game asks for confirmation) | load dialog, `'save T-Dialog-links','key Enter','wait 25','click 0.02 0.5','wait 6'` (a click at the left edge walks the hero into the dialog) |
| Options → performance page; fog row left arrow (off) / right arrow (on); apply | `'key Down 2','key Enter','wait 3','key Up 9','key Enter','wait 3','key Up 9','key Down','key Enter'`; `'click 0.5156 0.5855'` / `'click 0.6897 0.5855'`; `'click 0.6027 0.7234'` – the keys move nothing on this page, and Esc does not leave it |
| Trade window (`T-Händler-links`, loaded from within the game) | after loading `'mouse 0.5 0.5','key Space','wait 1','click 0.46 0.44','wait 3'` = dialog, `'click 0.405 0.917','wait 3'` = trade (seen once, Korean copy; the trader can stand elsewhere) |
| Walk/run in `T-draussen` | load dialog, `'save T-draussen','key Enter','wait 25'`, then `'press 0.5 0.4 1500'` (144 px from the center), `'press 0.5 0.3 1500'` (288 px), `'press 0.5 0.12 1500'` (547 px), `'click 0.62 0.5'`, `'dclick 0.38 0.5'` |
| Minimap in `T-draussen` | load dialog, `'save T-draussen','key Enter','wait 25','mouse 0.5 0.5','key Space','wait 1','key M','wait 2'` – the minimap opens top center (about 0.37–0.45 × 0.06–0.20); the healer's green plus sits up left of the hero's blue one |
| Talk distance in `T-draussen` (F83) | load dialog, `'save T-draussen','key Enter','wait 25','mouse 0.5 0.5','wait 1','click 0.382 0.310','wait 8'` – at 1920×1080 the healer stands up left in front of the house, about 275 px from the hero; with `LogLevel=debug` the log shows "Talk: agent … px away - the hero runs there first", then "reached at … px - talking", and the dialog is open |
| Elven Sight's skill text (`T-Wand`) | load dialog, `'save T-Wand','key Enter','wait 25','click 0.435 0.985'` ("Fähigkeiten"), then the arrow left to the warrior path and hover Elven Sight (top left of "Pfad des Waldläufers"): DE `'click 0.7985 0.794'`, `'mouse 0.873 0.7222'` (window bottom right); EN `0.4668 0.1708` / `0.5414 0.1028`, FR `0.518 0.1708` / `0.5926 0.1028` (window at the top – each copy keeps its own position); between steps `'exec …\local\tools\cheats\Set-ElvenSight.ps1 <0-5>'`, move the mouse away and back |
| Ranger sight's skill text (`T-Wand`) | as above, but the arrow right to the survivor's way and hover Ranger sight (path of talents, top row, 2nd icon): DE `'click 0.8875 0.794'`, `'mouse 0.7688 0.8451'`; EN `0.5558 0.1708` / `0.4371 0.2219`; FR `0.607 0.1708` / `0.4883 0.2219`; between steps `'exec …\local\tools\cheats\Set-RangerSight.ps1 <0-5>'`, `'mouse 0.5 0.3'` (EN/FR `0.5 0.7`), back to the icon, `'wait 1.5'`; the tooltip opens below left of the icon (2026-11-28) |
| Light circle at a north wall (`T-Wand`) | load dialog, `'save T-Wand','key Enter','wait 25','mouse 0.5 0.5','click 0.5 0.565','wait 5'` (walk south so the circle fades in), `'click 0.5 0.45','wait 5','shot wall'` (back to the wall) – without the mod at 1024×768 `'mouse 0.5 0.5'` instead of `0.9` before the menu keys, clicks `0.62` / `0.41` |
| Key repeat in the save name | save dialog as above, `'type abcdefghijkl'`, `'hold Back 1000'`, `'hold Left 1000'`, `'key Right'`, `'key Del'` |
| Window state around Alt+Tab (full screen) | `'wait 16','state menu','mouse','key F10','wait 2','key 0x12','wait 2','alttab','wait 3','state away','refocus','wait 3','state back'` (borderless: popup 2560×1440 in all three states) |

## Windows, 1600×900 windowed (DE and EN)

Valid only at 1600×900 windowed – not run in full screen, and the load-list positions are from an older save set.

The main menu skips disabled entries: from the top `key Up 9` lands on "New", `Down` = Load, `Down 2` = Options, `Down 4` = Credits. Esc leaves neither an options page nor an open letter – Esc in game opens the game menu.

| Goal | `-Steps` (after `'wait 15','mouse 0.5 0.9','wait 1','key Up 9'`) |
|---|---|
| Options menu / picture settings | `'key Down 2','key Enter','wait 3'` / then `'key Up 9','key Enter','wait 3','key Up 9','key Enter','wait 3'` |
| Key configuration | `'key Down 2','key Enter','wait 3','key Up 9','key Down 3','key Enter','wait 3'` |
| Credits | `'key Down 4','key Enter','wait 5'` |
| Trader dialog and trade window (`T-Händler-links`) | `'key Down','key Enter','wait 3','save T-Händler-links','key Enter','wait 14','mouse 0.5 0.5','key Space','wait 1','click <trader>','wait 3'`, then `'click 0.355 0.867'` (hand icon = trade). Space pauses the game right after loading; the trader still stands in different spots between runs (`0.406 0.428` or `0.469 0.433` – check with a `shot` first); without the mod the save loads faster (`wait 10`). |
| Skill panel / diary map (any loaded save) | `'click 0.40 0.978'` / `'click 0.4526 0.937'`; the icon bar's Divinity logo (`0.459 0.978`) opens the game menu |
| Inventory chest tab / letter / book 1 | `'click 0.5444 0.4778'` / `'click 0.4013 0.5367'` / `'click 0.4363 0.5344'` (the inventory sits at the same absolute pixels as at 2560×1440) |
| Letter (`T-Brief-Buch-Inventar`): close it | `'click 0.3252 0.5675'` (its ✕) |

## Steam Deck, 1280×720 (Game Mode, `deck.sh … steps`)

Steps in `tools/testrun/deck-steps.sh`. A click must hold the button for a moment (an instant down/up is ignored by the game). Picture area 800×600 in the middle for the menus. The inventory, letter and book open at places stored in the save – navigate step by step with a shot after each action.

| Goal | `steps` |
|---|---|
| Skip the intro | `key Escape wait 3 key Escape wait 3 key Escape wait 6 mouse 0.5 0.95` |
| Main menu entries (from the top: `key Up*9`; disabled entries are skipped) | Neu / Laden / Optionen at `click 0.5 0.504` / `0.5 0.56` / `0.5 0.671`; in game (all entries active) `key Up*9 key Down*2 key Return` = Laden, `Down*3` = Sichern, `Down*7` = Beenden |
| Options page row 1 / 2 / 3; Abbrechen; Zurück | `click 0.5 0.449` / `0.5 0.504` / `0.5 0.56`; `click 0.344 0.8375`; `click 0.5 0.8375` |
| Load/save list row n (n = 1 at the top) | `click 0.345 <(199 + 17·(n−1)) / 720>`, then ✓ `click 0.609 0.7125`; "really load?" ✓ `click 0.476 0.529`; save name field `click 0.445 0.7125` |
| Quit (menu "Beenden", then ✓) | `click 0.5 0.840`, `click 0.476 0.521` |
| `T-Brief-Buch-Inventar` (T1.26-D save state): chest tab / letter / close / book 1 | `key i`, `click 0.673 0.6` / `click 0.4945 0.6736` / `click 0.399 0.686` / `click 0.538 0.671` |
| Diary / close it | `key q` / `click 0.770 0.851` |
| NPC dialog (`T-Dialog-links`) / close it | `click 0.02 0.5 wait 6` / `click 0.309 0.951` |

At 1280×800 (Game Mode, `Resolution=auto`; 2026-11-29): main menu Laden / Optionen / Beenden `click 0.5 0.575` / `0.5 0.703` / `0.5 0.894` (✓ `0.475 0.519`); load list row n `click 0.32 <(239 + 17·(n−1)) / 800>`, ✓ `0.608 0.691`, in game "really load?" ✓ `0.475 0.526`; Optionen → Video `0.5 0.449` → Leistung `0.5 0.511`; there "3D Schatten" ◀/▶ `0.526 0.576` / `0.873 0.576`, Übernehmen `0.699 0.895`, Zurück `0.5 0.895`; skill window (icon bar) `click 0.370 0.981`, then ◀ to the warrior path `0.684 0.309`, Elven Sight `mouse 0.833 0.178`. Without the mod (1024×768): Laden `0.5 0.569`, row n `0.28 <(223 + 17·(n−1)) / 768>`, ✓ `0.636 0.70`, Beenden `0.5 0.902`, ✓ `0.471 0.52`.

By keyboard at 1280×800 (2026-12-19), quote the `*`: after `start` `wait 3 key Escape wait 3 key Escape wait 4 key Escape wait 6 mouse 0.5 0.95 wait 1` (intro, menu), then `key 'Up*9' key Down key Return wait 3 save <name> wait 1 key Return wait 12` = load. In game first `key Escape wait 2 mouse 0.5 0.95 wait 1 key 'Up*9'`, then `key 'Down*2' key Return wait 3 save <name> wait 1 key Return wait 2 click 0.475 0.526 wait 12` = load; `key 'Down*3' key Return wait 3 click 0.445 0.691 wait 1 key End key 'BackSpace*45' type <new name> wait 1 key Return wait 8` = save; `key 'Down*7' key Return wait 2 click 0.475 0.519 wait 8` = quit. Quicksave and quickload: `key ctrl+s` / `key ctrl+l` have no effect (sent to the window), but real key events without `--window` work: on the game's display `xdotool keydown ctrl`, `keydown s`, `keyup s`, `keyup ctrl` with 0.3 s between them. Saving under a name that exists opens a question that catches the next keys – use a new name each time. Copied saves need time stamps at least a second apart, else `save <name>` picks a wrong one. Do not leave `T-Gegner-Distanz-LBogen-RMagie` running: the skeleton kills the hero within two minutes.
