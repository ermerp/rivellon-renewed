# Patch 1.34A / EXE 1.0034A (on hold)

**Decision (2026-10-18):** 1.0062A is the main target. 1.0034A is on hold; `C:\dev\rivellon-renewed\dd-test-134` stays as an untouched reference copy.

## Version history

1.0029A (release) → 1.0031A/1.0032A (hotfixes) → 1.0033A (patch 1.33, Apr. 2003) → 1.0034A (May 2003, fixes the black-map bug of 1.33, removes SafeDisc). Digital versions (1.0062A) use the 1.0029A game data. 1.34 also appeared in German (CDV, per RPG Codex) – no official source found.

## Digital versions and older patches

- **Digital line according to OGDB** (`ogdb.eu`, article 421, state of 2013; read from forum posts and Larian's notes, no files checked by its author or by us):

  | Version | Where, when | What the article says |
  |---|---|---|
  | 1.004A | GOG, end of 2009 | built on a master of 1.0029A; Larian's notes: more resolutions, crashes fixed, encumbrance no longer removes items, spellbooks respect the level, weapon expertise in percent, True Sight, bow and crossbow expertise take effect, Divine Eye lifts the fog of war, Scorpion Trap weaker, resurrected enemies die after a region change |
  | 1.005A | Steam, 2012 | takes back the fixes for True Sight, bow and crossbow expertise and damage bonuses |
  | 1.0061A | GOG, Steam, Anthology | contains parts of the 1.0034A source, undoes some fixes of 1.005A; brings the music bug |
  | 1.0062A | April 2013, first in Larian's forum | fixes the music bug; new `div.exe`, `DivDialogSystem.dll`, `OsirisDLL.dll` |

  Reason given: the final source of 1.0034A was never archived. That explains why 1.0062A has some later fixes and lacks others; which ones is not listed anywhere. The article names about 22 bugs fixed in 1.33/1.34 that are back in the digital versions.
- **Same story data as 1.34 does not prove a bug fixed:** the Steam story is dated 2002-08-19, before the first release. Where Larian's notes list a fix but the story does not differ from 1.34, the fix may sit in other data (regions, start data) or in the EXE. 17 bugs of the notes are in this group; tried in the game, some occur and are fixed by the mod, others did not occur in 1 to 2 tries, which proves nothing, because the persons and items of the saves used come from the patched game.
- **The first release, read from the US CDs (2026):** `div.exe` has FileVersion 1.0.0.29, built 2002-08-22, SHA-256 `a777d764ee2f8f0cf317d84f95d6d3a52e7b672137543d6154263a79267f96b9`, SafeDisc like 1.31–1.33 (`.text` entropy 7.98; not removed, so no code comparison). The images matched Redump's SHA-1 values and are no longer kept. That it is "1.0029A" is inferred: the letter stands in no EXE as text we could read, 1.34 shows its "V1.0034A" only in the menu.
- **The English Steam version has the data of the CD:** story, dialogs, regions, start data and `dat\` files are byte-identical, except `shroud.x0`–`x4` (the CD equals 1.34, Steam differs) and `global.cmp` (Steam has six more French text files). The German Steam start and `global\` data are identical too, apart from the scrying pictures; the German dialogs were not compared. So whatever 1.31–1.34 changed in story and dialogs is what our comparison with 1.34 shows.
- **`data.000` of the start data against 1.34:** 50,837 bytes differ, of which 49,390 are stale pointers, 1428 filler and 16 clock; three are real (Joram as a story person, Garth's goods), both covered by the mod. In `dialogs.000` two start values differ (Trevor: a fault, [dialogs.md](dialogs.md); Lain: no effect).
- English patches 1.31–1.34 from RPGWatch (`rpgwatch.com`, info page 11) in `C:\dev\rivellon-renewed\downloads\rpgwatch_patches`, never executed; 1.31 and 1.32 unpacked to `en131` and `en132` there. A mirror without published digests; its 1.34 is byte-identical to our `DivPatch_English.exe`. SHA-256: `DivEnglish_Hotfix131.exe` `30933d452276bafa5b9dc02ccd5b11edaddb54722181c8eb8b3ff5ae7c650da1`, `…132.exe` `a888c0da69803b5f8eb1bcd6f21d8d30caa08d162b6aa6e5641f147bbfece249`, `…133.exe` `78e8328710079cf177a55047facf8f4a77e5f5ff73e83b3ba04b64fe91ca9a1d`.

## 1.31 and 1.32: code encrypted, function tables readable

- Each patch holds a whole `div.exe` (SHA-256 1.31 `711c32a52d0c0c59dde94f3df7397804bb96345f0be391ce427296822b6ed319`, 1.32 `bda439a2399e1364b15b0f4972e63f3251a3ad6ea28491fda05073d551b318d7`), both protected with SafeDisc 2.80.10: `.text` is encrypted (entropy 7.995 of 8, no function prologues; 1.34: 6.70), `.data` mostly. 1.33 ships the same protection files (not unpacked). **We do not remove the protection**, so no code comparison with these versions.
- `.rdata` is not encrypted. Its tables of virtual functions give the start addresses of many functions: 1956 anchor pairs 1.31 → 1.32 and 1340 pairs 1.32 → 1.34. Two anchors that move apart show that code between them changed its size. This shows where, never what; functions are aligned to 16 bytes, so small changes can stay invisible, and a function moved by the linker looks like a pair of opposite changes.
- 1.31 → 1.32: `.text` grew by 1248 bytes net, spread over the whole EXE. Results for single bugs: `engine-bugs.md`.

## Patch contents

`C:\dev\rivellon-renewed\downloads\DivPatch_English.exe` (SHA-256 `132BE8A2ED741FB055449FB4983D0CCD5016C0D967ACCE6B0A21088D979B3D01`, self-extracting RAR, unpacked with `7z x -trar` to `C:\dev\rivellon-renewed\downloads\patch134_en\files`, never executed). 80 files:

- `div.exe` 1.0.0.34 (SHA-256 `E5664343DA564BF015CD0136E50FD1A79FC1AF1B84EAFE4D9A8760C17E427639`, VC6, base `0x400000`, no ASLR, not LAA) – multilingual; imports **`Osiris.dll`** (not `OsirisDLL.dll`), `unrar.dll`, `MSVCRT.dll`; contains CD prompts and `cdrom path`.
- `DivDialogSystem.dll` 1.5.0.1 – different interface (`unsigned short*` strings), only for the 1.0034A EXE. Older `slash1–4.dll`. `DoSomething.exe` = installer helper.
- Changed data: `Dat\global.cmp`, `Dat\treasure.cmp`, `Global\region.000–007`, `Main\startup.v2\` (49 files; vs. `main\startup`: 20 changed incl. `story.000/001`, `items.000`, `data.000`, `world.x0`, `shroud.x*`, `inv.*`; 2 new `mapv.1/2`).
- `Localizations\English\dlg.v2\`: `dialogs.div` and `dialogids.dat` identical to the German Steam `dlg.v2\Male`; only `dialogtxt.dat` is language-specific.
- The 1.0062A EXE has no `dlg.v%d`/`startup.v%d` strings → it ignores `dlg.v2` and `startup.v2`; the 1.0034A EXE uses them.

## Story versions, and loading saves of patched games

- **The story file names its version in the header** (`story.000`, text at offset 58): Steam `2.7.68`, written 2002-08-19; patch 1.34 `2.0.26`, written 2003-04-16. The patch's file is the newer one, but its number is lower. Every save carries its own `story.000` with the version it was made with.
- **What 1.0062A does on a load (`0x516FF0`, confirmed in the game, T1.74-W; the mod's corrections on the way: [story-fixes.md](story-fixes.md)):** if the save's story number is lower than that of `main\startup\story.000`, it loads the save's story, calls `COsiris::PrepareMerge`, loads the installed story and calls `COsiris::Merge`; otherwise it loads the save's story as it is. The switch for this is the config key `patching` (settings `+0xFC`, default 1). By the numbers, saves of a game patched to 1.34 count as older and get the Steam story: after the load all 4918 rules are those of Steam, goal states and named facts are kept. What else they hold (items, objects, persons) stays from the patched game.
- **Saving such a game again crashes 1.0062A** (also without the mod; exit code `0xC0000417`, `items.000` stays empty): 1.34 stores generated weapons with an extra bonus for their weapon class (Sword, Bow, Backstab, … – ten in all) whose list of names is empty, and the item save `0x4B5030` takes the first name of every bonus (`0x4B53D5` in the loop that counts, `0x4B553F` in the one that writes).
- **Why passing over them loses nothing (`[Fixes] PatchedSaves`):** the two loops look for the bonus made for this one generated class – its first name is the class's own name – and store its definition. A bonus without names is never that one. The bonus itself is stored a second time, by name, in the item part of the same record (`0x4B4910`), and there it stays. Bonus fields: `+0x24` name, `+0x64`/`+0x68` list of names, `+0x74` mark "made in this game"; bonuses with the mark and without names the game already passes over itself (`0x4B5383`, `0x4B54ED`), with the jump the mod reuses. The mark must not be set instead: `0x4B4910` leaves marked bonuses out of the item part.
- **Checked in the saved files (T1.77-D):** names, values, bonuses and weapon class bonuses of all items are the same before and after, also after a second load and save; only the nameless definitions are gone. 1.34 also marks the 91 ordinary classes in the item list as generated, 1.0062A writes them without that mark.

## Working copy `C:\dev\rivellon-renewed\dd-test-134`

Copy of `dd-test` plus from the patch: `div.exe`, `Osiris.dll`, `DivDialogSystem.dll`, `Dat\global.cmp`, `Dat\treasure.cmp`, `Global\region.000–007`, `main\startup.v2\`. Steam `slash1–4.dll` kept.

## Test results (automated, windowed, dgVoodoo2)

- Intro off, 1920×1080: German main menu "V1.0034A", drawn top-left (not centered).
- Intro on, 1024×768: CD prompt "Bitte legen Sie die CD namens SPIEL-CD …" instead of the videos.
- Intro on, 1920×1080: crash after 3–5 s, access violation in `slash1.dll` (Steam build offset `0x1d76d`, patch build `0x1b0bd`); `cdrom path` does not help. Likely the CD-prompt/video path; a fix would redirect the CD lookup to `static\`.
