# Verified input sequences: Steam Deck

Input for `deck.sh … steps`. How the game reacts to keys and mouse, and what the test saves hold: [test-sequences.md](test-sequences.md), first section. Access: [steam-deck.md](steam-deck.md).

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
