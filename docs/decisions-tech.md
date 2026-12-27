# Decisions – plugin and engine work

One line per decision with its reason; part of [decisions.md](decisions.md) (project, direction, platforms), text and fonts: [decisions-fonts.md](decisions-fonts.md), sight: [decisions-sight.md](decisions-sight.md). Rejected approaches: [rejected.md](rejected.md).

## Plugin core

- **MinHook v1.3.4 via FetchContent (pinned commit), own CMake target** – same static CRT/x86 settings as the plugin.
- **Own SHA-256 instead of bcrypt** – hashing runs in `DllMain`, where loading `bcrypt.dll` under the loader lock is unsafe.
- **Deferred start via a watcher thread** – hooks go in once the window of class `Divinity` exists (loader lock; the renderer DLL is not loaded before).
- **Log history:** previous start as `RivellonRenewed.prev.log`, older ones in `RivellonRenewed\logs\` by start time (`[General] LogHistory`, default 20) – testers restart often and report by screenshot time; the start time comes from the log's first line (NTFS keeps old creation times).
- **The plugin, not the setup, copies `savegames` before the first start with v0.03 (`[General] SaveBackup`)** – the Deck has no setup and on Windows it is optional; the copy lies beside `savegames`, not in `RivellonRenewed\`, because players and the uninstaller delete that folder.
- **The copy runs in the export `InitializeASI`** – the ASI loader calls it on the main thread before the game's own code and outside the loader lock, so it is certain to finish before the first load or save, without a signature (also in the Russian edition) and without a second thread; there is no window yet that could count as hung.
- **A finished copy is recognized by its folder name alone, also "there was nothing to copy"** – it is written under another name and renamed last; the note for "no saves" must outlive the mod's folder and INI, otherwise a reinstall would take saves made with v0.03 for the old ones.

## Input and movement

- **Hotkeys via a `WH_GETMESSAGE` hook on the game thread** – independent of who owns the window procedure (dgVoodoo2, WineD3D); swallowed keys become `WM_NULL`.
- **No F10 and no Alt combinations as default hotkeys** – a missed key puts the game into Windows' menu mode.
- **F10 and a lone Alt reach the game as normal keys (`[Features] BlockMenuKey=1`)** – they put a framed window into Windows' menu loop (the "F10 softlock"); rewriting keeps the key for the game.
- **Own key repeat for Backspace, Delete, Left, Right in text fields (`[Features] KeyRepeat=1`)** – human's wish; the text fields act on key-up, so the hook posts one key-up at once and more from a timer (no memory access); `[Input] RepeatDelay=300` ms, `RepeatRate=15`/s – Windows' 500 ms / 30/s felt wrong.
- **Walk/run circle as a fixed pixel radius, default 225 px at every resolution (`[Movement] WalkRadius`, `original` = 3/8 of the screen height)** – the world is drawn 1:1, so pixels mean the same world distance everywhere; value from the human's feel test (T1.19-W); set in the INI only.
- **Double click = run for click moves (`[Movement] DoubleClickRun`, default on)** – a single click always walks in the original.
- **The hero stops when a held button is released (as in the original)** – the human finds it right.
- **Sight fix by raising the hero's sight only during the hero -> agent test (`[Sight] Range=screen`)** – the test serves only the fading and clicks; AI perception uses other functions and stays unchanged; adding the screen's half width beyond 800×600 (variant b) keeps every sight bonus at its size in tiles (human's choice); a detour that sets and restores one field is smaller than rewriting the test.
- **Clicks on agents follow the larger sight by default (`[Sight] Clicks=follow`)** – in the original everything visible was clickable, and with full Elven Sight (48 tiles) the hero could click far beyond any original screen; confirmed by the human after ranged combat with bow and spell (T1.44-W: "if I see more, I want to reach more"; `original` keeps the old limit).
- **Combat ranges by detours on "sees as an enemy" and the four fight controllers (`[Sight] Combat=screen`)** – the game compares ranges with the attacker's sight in these five places, so setting the sight for the call reaches all of them without touching story perception (`0x4356F0`); the hero is taken from the presentation test instead of a fixed agent id or vtable.

## Window and graphics

- **Borderless full screen through dgVoodoo2's `FullscreenAttributes = fake`, set by the mod, default on (`[DgVoodoo] FullScreen=borderless`)** – the human plays full screen and wants Alt+Tab; dgVoodoo already does it, no window code of our own.
- **dgVoodoo's watermark switched by the mod (`[DgVoodoo] Watermark`, default off)** – rewriting one key in `dgVoodoo.conf` at every start is simpler than intercepting its config reads; `keep` leaves the file alone.
- **Windows full-screen optimizations: README note only, no compatibility flag** – the reported crashes did not show in nine runs (T1.20-W); a registry change by the installer is more invasive.
- **Fog on by default, the INI is the master (`[Features] Fog=1|0|keep`)** – Steam's `config.div` switches the ground fog off with `no fog`; the game's performance page writes its choice back into the INI.
- **3D shadows on by default, the INI is the master (`[Features] Shadows=1|0|keep`)** – without them walls do not block the hero's light circle, which the larger circle of `[Sight] LightCircle` makes more visible; a game option, not a rule change, so default-on like fog (the human, 2026-11-29).
- **Overlay base backend: DirectDraw/D3D6 at `DllSlashedEndFrame`** – the only path that works with Windows ddraw, dgVoodoo2 and WineD3D.
- **Overlay text: own glyph blitter through the game's `CD3D6VideoMem`** (`DllSlashedGetInfo(3)`) – repeats the mid-scene lock/write/unlock the game does every frame, so the path is proven on all platforms and pixel formats and allows alpha blending.
- **Overlay for v0.01: start banner for ~5 s, FPS off by default** (`[Overlay] Status=banner|always|off`, `ShowFps`, `[Keys] ToggleFps` Ctrl+Shift+F2) – the game reads the screen for a save's preview picture, so a permanent overlay ends up in every save. README known issue: FPS can appear in save pictures.
- **Start banner in the game's look, top left at fixed pixel sizes (`[Overlay] BannerLook=game`)** – "RIVELLON RENEWED" in the menu family at `fontbig24`'s size, "v0.01" in the load list's white (`fontn2`), "ACTIVE" in the load title's green (`fontgr1`), pen x 18, baseline y 38; capitals because Uncial Antiqua's lowercase misreads. Human's choice (variant 1, `t1.17\03`).
- **Own option arrows: plain triangles in the original's box and measured style (variant A)** – human's choice from five shapes; smooth like the original, no menu gloss.
- **Workaround `[Fonts] ShortLabels` (DE "HINTERGRUNDGERÄUSCHE" → "HINTERGRUND")** – the only label over an arrow.

## Testing

- **Automated walkthroughs by real input (`Start-GameTest.ps1 -Steps`) with known sequences** – only when the human has said the PC is free.
- **`Start-GameTest.ps1` runs in full screen by default (`-Windowed` for the old way), all-black shots are kept and marked `-BLACK`** – players run borderless full screen, and a real black screen must show up in the results instead of being skipped.
- **`Start-GameTest.ps1 -Intro`** – the EN copy ships `startup logo 0`; DE and EN must run under the same conditions.
- **Resolution tests set `config.div` and offsets 0x0C/0x10 of `slashed-d3d6.cfg` directly** instead of running `configtool.exe` – scriptable, same effect.
- **Item skill fix on by default (`[Fixes] ItemSkills=1`), no repair of old saves** – a plain fault, not a rule change; values that are already too high cannot be told apart from real bonuses (human, 2026-12-19). Saved values are put back instead of skipping learn and raise as 1.34 does, because skipping probably loses a raised skill level.
- **Death animation fix on by default (`[Fixes] DeathAnimation=1`)** – a plain fault, not a rule change; named after the animation because the stun, not the frost, sets it off (human, 2026-12-19). It sets the missing field for every animation instead of only deaths, because the game forgets it for all of them.
- **Garth's trade fix on by default (`[Fixes] StoryGarthTrade=1`; exception to rule 4)** – a second list of goods set by mistake leaves him almost nothing to sell; the same correction makes him refuse a hero he dislikes (attitude below −25 instead of −75), as in Larian's patch 1.34. The gain for every player outweighs the stricter limit (human, 2026-12-22).
- **Vampire scene fix on by default (`[Fixes] StoryVampire=1`)** – it protects hero and vampire only until the scene is over; the bats that can kill the hero afterwards are a danger of the original, too (seen with and without the fix), and can be fought before the scene or survived with a pause and a healing potion (human, 2026-12-23; numbers in `docs/re/story-fixes-tests.md`).
- **The fight at the troll bridge waits for the hero's sight, not for a smaller region** – the region is a file of the game, and only the sight says whether he could have helped; the guards' judgement stays as Larian wrote it (`[Fixes] StoryBridgeTrolls`).
- **Skill damage fixes on by default (`[Fixes] TrueShot`, `CrossbowExpertise`, `LightningDamage`, `ShieldExpertise`, `SpearThrow`)** – the skills now do what their own text says. For the thrown spear this also ends a flat damage that Larian's support called overpowered; a stronger variant (100 to 140 %) was dropped as a balance change of our own (human, 2026-12-27); `docs/re/skill-damage.md`.
- **`BanishDamage`, `DivineDeathDamage`, `EmbraceShadows` on by default, `ScorpionTrap` off** – the first three do what the skill's own text says, for the hero only: monsters that cast Divine Death at him get no stronger. The scorpion's text and the game agree on level 100 to 500; only the table's name speaks against it, so making the trap weaker is a change of the rules (`docs/re/skill-tables.md`).
- **Summoned creatures keep their side while the hero is disguised (`[Fixes] SummonsInDisguise`)** – only the test for enemies is answered differently, for his own side and the one he has taken. Moving the creatures to his new side made them attack guards and citizens, no other side is neutral to everybody, and a changed side would stay in the save (`docs/re/summons.md`).
- **Frost resistance off by default (`[Fixes] FrostResistance=0`)** – patch 1.34 has the same behaviour, and the change shifts the balance for hero and enemies (rule 4); `docs/re/frost.md`.
- **Timmy's region loses its two corners on the hill instead of getting the shape of 1.34** – no data of Larian's patch in the repo, and the fault lies in these two corners only (`docs/re/regions.md`).
- **Story bugs are corrected in a temporary copy of the story file at load time (`[Fixes] Story*`, `docs/re/story-fixes.md`)** – no Larian file in the repo, saves and game files stay untouched, and running games get the fixes too. Not chosen: the story of patch 1.34 (Larian's file, and its version number is lower), editing the loaded rules in memory (needs the engine's inner structures and list allocations; a file can be checked as a whole before it is used).
- **Bug research and fixes are tested on the Steam Deck first, then checked on Windows in DE and EN** – real input blocks the PC, and a fix has to work on both anyway (human, 2026-12-19).
- **The mod declares the game DPI-aware (`[Display] DpiAware=1`, on by default, `src/features/displayscaling.cpp`)** – above 100 % display scaling Windows otherwise gives the game a smaller virtual screen and enlarges its window, which blurs the picture (human, 2026-12-26, seen at 150 %). Per monitor instead of what the compatibility flag `HIGHDPIAWARE` does, so it does not depend on the scaling at logon or on the second monitor; a flag set by the player wins. Not under Wine/Proton, where nothing is to be fixed.
