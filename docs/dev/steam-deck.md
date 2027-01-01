# Steam Deck access (SSH)

The Deck is the first choice for tests in the game. If it does not answer, it is off: ask the human to switch it on. Input sequences: [test-sequences-deck.md](test-sequences-deck.md).

## Connection

- `ssh deck@<deck-ip>` (the real IP is in Claude's local memory, not in the repo – else ask the human; key auth, `~/.ssh/id_ed25519`); always `-o BatchMode=yes -o ConnectTimeout=15`. Unreachable → off or asleep, ask the human.
- Run remote scripts from the **Bash tool** with a heredoc: `ssh -o BatchMode=yes deck@<deck-ip> 'bash -s' <<'EOF' … EOF`. Not from PowerShell 5.1 (strips inner quotes); no files with CRLF/BOM.
- `pgrep -f div.exe` matches itself – use `pgrep -x div.exe`.

## Game and files

- Game folder: `~/.local/share/Steam/steamapps/common/divine_divinity` (German, same `div.exe` as on Windows; 1280×720 in `config.div` and `slashed-d3d6.cfg` – PC-vs-Deck comparisons run at the same resolution on both). Savegames in `savegames/`.
- Launch options live in `~/.local/share/Steam/userdata/<id>/config/localconfig.vdf` (apps block `"214170"`, key `"LaunchOptions"`). Steam rewrites the file when it exits, so set them only with Steam shut down: in Desktop Mode `DISPLAY=:0 steam -shutdown`, wait until the `steamrt64/steam` process is gone, back up the file, edit, then `steamos-session-select gamescope` switches to Game Mode and Steam reads it (2026-11-29). Clearing them in Steam's dialog was not saved once (the old value was still there after a shutdown). For the mod: `WINEDLLOVERRIDES="winmm=n,b" %command%`; `PROTON_LOG=1` writes `~/steam-214170.log` (overwritten on every start).
- Steam screenshots (Steam+R1): `~/.local/share/Steam/userdata/*/760/remote/214170/screenshots/`.
- Backups of the Deck's savegames and game-folder backups on the PC: `C:\dev\rivellon-renewed\backups\deck-divine_divinity-<YYYYMMDD-HHMMSS>`; `deck.sh install` also keeps `_backup_rr_<time>` in the game folder.
- **First start after a (re)install:** Steam runs the game's install script, then `configtool.exe` ("Slashed Configuration", display `:1`; "Apply & Close" deletes `slashed-d3d6.cfg`, the game writes it again on exit) – and that first `div.exe` runs **without the launch options** (no mod): quit it from the menu, the next start has them. In Game Mode Steam started that next run by itself right after the quit (seen once, T1.38-D).

## `tools/testrun/deck.sh`

`deck.sh <user@host> check|install|testsaves|start|steps|fetch|uninstall` (usage at its top):
- `check` (read only) first: no `div.exe` running, no foreign files in the game folder, renderer `slashed.cfg` = 0 (Direct3D 6 – the overlay draws only through `slash1.dll`), resolution. Anything unexpected: stop and tell the human.
- `install [--loglevel debug|info] [--probe]` backs up saves and configs, installs, writes the launch-options file; `--probe` adds the research probe (below), without it an installed one is removed; `testsaves <names>` copies `T-*` saves that are not on the Deck yet.
- `start` starts the game through Steam and waits for the overlay's first frame; `steps [--out <dir>] <steps>` sends input with `xdotool` on the game's Xwayland display and takes screenshots with `gamescopectl screenshot` (the game's own surface, no Steam UI) – **Game Mode only**, and a shot only while gamescope reports app 214170 as focused (rule 11). Steps in `tools/testrun/deck-steps.sh` (also `save <name>` in the open load list).
- `install` puts the marker `RivellonRenewed/intro-shown.txt` there, so the mod does not play a missed intro; `--first-intro` leaves it out, `--no-logo` switches the logo off too.
- `fetch` copies logs and the Proton log to `C:\dev\rivellon-renewed\screenshots\deck\`; `uninstall` removes the mod (then clear the launch options).
- Switching to Desktop Mode ends a running game; the human must not touch the Deck during a run.
- `fetch` failed once with "This does not look like a tar archive" (2026-11-29) – `scp` the log directly then.
- A fresh install has the game's "3D shadows" off; the mod switches them on (`[Features] Shadows`). Steam screenshots (STEAM + R1) land in `~/.local/share/Steam/userdata/<id>/760/remote/214170/screenshots/`.
- Over non-game windows `xdotool mousemove --window` does not move the pointer – use `mousemove_relative`. A click must hold the button for a moment. Deck shots can lag one step: wait 3–4 s before a `shot`.
- After a round: `install --loglevel info` (keeps the backup step).

**Test rounds** (without the mod, with the probe, with test saves): skill `deck-round` (not in this repo) – opens the round with a hash list and a copy, closes it with a checked restore.

## Research probe (`tools/probe/probe.cpp`)

`build/Release/ddmod_probe.asi` runs inside the game on Windows and on the Deck, is not shipped and only reads, unless `ddmod_probe.cmd` next to it holds commands (`list`, `script <id>`, `files`, `frost`, `resist <id> [value]`, `hit <id> <effect> <strength>`, `where <object>`, `chance`, `die … [stun]`, `cast <effect>`, `hold <n>`, story commands, `skill …`; top of `probe.cpp`, `story.h` and `skills.h`) – those change the game, throwaway saves only. It writes `ddmod_probe.log` next to itself (the start before: `ddmod_probe.prev.log`) – per game tick the hero's base sight and resistances (`HERO`), frozen/dying/corpse/stun marks of every agent (`AGENT`), the death animation's callback tick (`DEATH`, with `MISSED`) and agents that stay dying (`STUCK`), class changes (`CLASS`) and how deep the calls of a polymorph are nested (`CALL … depth`). Its tick number (first column) counts rounds of the main loop, not the game clock: after a load from within the game the loop ran at 90 rounds/s with 30 clock ticks/s (also without the death animation fix) – measure durations by the clock values in the `DEATH` lines. Fixed addresses, so it stays off unless `div.exe` is the verified 1.0062A.

- Deck: `deck.sh … install --probe`, `fetch` brings the log. Windows: copy the file into the working copy, delete it afterwards. Check in the log that a command arrived (`CMD` line) – once on Windows the command file vanished without one, cause unknown.
- At the end of the game the C runtime closes files after the probe's own objects are gone; its file functions must do nothing of their own from `DLL_PROCESS_DETACH` on, else `div.exe` stays in an endless loop at 100 % of one core.
- Bug research starts on the Deck, so the PC stays free; a finished fix is checked on Windows in DE and EN.
