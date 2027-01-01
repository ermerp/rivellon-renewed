# Developer workflow

Build, install, test scripts and tools on the Windows dev PC. Steam Deck: [steam-deck.md](steam-deck.md); input sequences: [test-sequences.md](test-sequences.md), Deck: [test-sequences-deck.md](test-sequences-deck.md); analysis and research tools: [research-tools.md](research-tools.md); pitfalls: [pitfalls.md](pitfalls.md).

## Build

- Requirements, build and unit test commands: [building.md](building.md).
- Tools: **MSVC** build tools `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`; **7-Zip** `C:\Program Files\7-Zip\7z.exe`. Analysis and research tools: [research-tools.md](research-tools.md).
- The `.asi` has a static CRT and must build `/W4` clean.
- Unit tests: read the whole output, never filter it.
- A new unit test must have failed once: build the defect it guards against in a separate `git worktree` (never by checkout in the working tree) and show the failure.

## Release zip (`tools/release/New-Release.ps1`)

- From another shell: `powershell -Command "& '<full path>\New-Release.ps1' …"`; `-File` with a relative path fails (`$PSScriptRoot` is empty).
- `.\tools\release\New-Release.ps1 [-Ref <commit>] [-Suffix rc1]` → `build\dist\RivellonRenewed-<version>[-<suffix>].zip`, `<zip>.sha256` and `<zip>.commit` (the commit it was built from; `MOD_VERSION` from `CMakeLists.txt`). Builds only committed files (`git archive` of `-Ref`, default `HEAD`; it warns about uncommitted changes), x86 Release, unit tests must pass; a few minutes (MinHook and stb are fetched fresh). **Reproducible:** the same commit gives a byte-identical zip (`/Brepro` in `CMakeLists.txt`, zip timestamps = commit time) **when built in the same folder** – MSVC names anonymous namespaces (`?A0x…` in the RTTI) by a hash of the source file's absolute path, and `/Brepro` derives the PE time stamp from the content, so another `-OutDir` gives a different `.asi`. Release builds always use the default `build\dist`; a different SHA-256 there for the same commit means a changed toolchain or input.
- Two more files beside it: `RivellonRenewed-<version>.exe` (+ `.sha256`), the whole release in one program – `Publish-Release.ps1` puts it on GitHub, and the program of earlier versions downloads exactly this name; and `RivellonRenewed-<version>-nexus.zip`, the same release built with `MOD_ONLINE=OFF` (no internet code, no `UpdateCheck` in the INI), only for Nexus Mods.
- Fetches Ultimate ASI Loader from its GitHub release and its license from the tag's commit; pinned SHA-256 at the top of the script; the loader DLL must match `$AsiLoaderSha256` in `setup/setup.ps1`, so the uninstaller recognizes it. dgVoodoo2 comes the same way from its GitHub release; its four files must match `$DgVoodooFiles` in `setup/setup.ps1`. New version: `/release`, dependency check.
- Scans every file of the zip with Windows Defender (`MpCmdRun.exe -Scan -ScanType 3 -File <file> -DisableRemediation`: report only) and stops if one is flagged (`docs/lessons.md`, 2026-11-29). Defender's real-time protection may still remove a flagged file the moment it is unpacked or hashed – then the build stops earlier.
- Layout (paths in the game folder): `winmm.dll` (the loader), `RivellonRenewed.asi`, `RivellonRenewed.ini`, `RivellonRenewed.exe`, `RivellonRenewed-Setup.cmd`, `RivellonRenewed\RivellonRenewed.default.ini` (the INI once more, untouched) and `RivellonRenewed\version.txt` (both as the program writes them, for the next update), `RivellonRenewed\setup.ps1`, `RivellonRenewed\licenses\` (`RivellonRenewed.txt` = our `LICENSE`, `Ultimate-ASI-Loader.txt`, `dgVoodoo2.txt` = `setup/dgVoodoo2-notice.txt`, `MinHook.txt` from the pinned checkout; stb_truetype under its public-domain option needs none), `RivellonRenewed\dgvoodoo2\` (`DDraw.dll`, `D3DImm.dll`, `dgVoodooCpl.exe`, `dgVoodoo.conf`; never beside `winmm.dll`, `docs/decisions.md`), `RivellonRenewed\fonts\` (all of `assets\fonts`). The script reads the zip back and compares every entry with its source.
- **Trying `RivellonRenewed.exe`:** `--game <folder>` names the game folder; without it the program finds the real Steam or GOG folder by itself, so tests always pass a test copy. `--lang en|de|fr`; `--shot <file.bmp> <page> <width> <height>` writes a picture of one page without a window (`home`, `language`, `running`, `settings1` to `settings5`, `all`, `all-open`, `credits`, `remove`, `installed`, `failed`, `blocked`, `unreadable`; `update` = the page of a new version, in the window only, once GitHub has answered). `--deck` = input and button hints as on a Steam Deck. F11 switches full screen.
- **Trying an update:** configure a second build folder with an older `MOD_VERSION` and `-DMOD_UPDATE_API=http://127.0.0.1:8765/latest.json -DMOD_UPDATE_FILES=http://127.0.0.1:8765/`, serve a program made by `ddmod_pack` and a `latest.json` in the form of GitHub's answer (`tag_name`, `assets` with `name`, `size`, `digest`, `browser_download_url`) from there. Windows Defender can hold the fresh program for about 10 seconds at its first start.
- Smoke test of a zip: `robocopy C:\dev\rivellon-renewed\dd-steam-clean C:\dev\rivellon-renewed\dd-test-first /MIR`, `Expand-Archive <zip> C:\dev\rivellon-renewed\dd-test-first`, `RivellonRenewed\setup.ps1 -Install -NoPause`, `Start-GameTest.ps1 -NoIntro`, `setup.ps1 -Uninstall -NoPause`, then `robocopy … /L /MIR` – only files the game writes itself and the folder `savegames-backup-v0.04` (copy of the saves, `docs/versions/v0.04.md`) may differ. A working copy gets that folder at its first start too; `[General] SaveBackup=0` prevents it.

## Character check (`tools/release/Test-Encoding.ps1`)

- Finds text that was read with the wrong code page, invalid UTF-8 and replacement characters. Without options: every text file of `HEAD` (`-Ref <commit>`); `-File <file>`; `-Live [-Version <version>]`: what GitHub serves (pages of `main` byte for byte against `origin/main`, text of the release).
- **After every push of `main` and every edit of a release text: `-Live`.** `Publish-Release.ps1` runs it before and after publishing. On the dev PC a `pre-push` hook (`.git/hooks`, not in the repo) stops a push with garbled characters.
- Quote garbled text in the docs only in words, otherwise the check stops at it.

## Publish a release (`tools/release/Publish-Release.ps1`)

- Before: `CHANGELOG.md` "Unreleased" renamed to `## v<version> – <date>` with the release notes (they become the GitHub release text; relative links are rewritten to `blob/v<version>/…`), committed and merged; the final zip built from that commit with `New-Release.ps1` (default `build\dist`); `/release` done; `main` pushed.
- `.\tools\release\Publish-Release.ps1 -Version <version> [-NotesFile <md>] [-DryRun]` – checks the zip against its `.sha256`, `MOD_VERSION` at the recorded commit and that the tag does not exist yet; shows tag, commit, hash and notes; on `y`: annotated tag `v<version>` on the zip's commit, `git push origin v<version>`, `gh release create` with the zip and its `.sha256`. `-DryRun` needs no `gh`. Run it in a terminal of its own (it asks).
- GitHub CLI: `winget install --id GitHub.cli -e --source winget`, once `gh auth login`; shells opened before the install do not have it on the PATH – the script then uses `%ProgramFiles%\GitHub CLI\gh.exe`.

## Install into a working copy (`tools/testrun/DdTest.psm1`)

The module refuses the Steam folder.
- `Install-DdMod -GameDir <copy> [-ResetIni]` – copies the ASI loader as `winmm.dll` (never replaces a foreign `winmm.dll`; the pinned loader and the earlier ones in `$script:AsiLoaderEarlier` count as ours), `RivellonRenewed.asi`, `RivellonRenewed\fonts\`, `RivellonRenewed.ini` – rebuilt from the repo default every time (new keys and comments) with the values of the existing INI taken over (`-ResetIni`: pure default). Migrates a pre-rename install: removes `ddmod.asi`/`ddmod_fonts`, takes the values of `ddmod.ini` over (old file kept as `ddmod.ini.migrated`).
- `Install-DdMod` also copies the user setup (`RivellonRenewed-Setup.cmd`, `RivellonRenewed\setup.ps1`, `RivellonRenewed\dgvoodoo2\` from `downloads\dgvoodoo2_87_8`; `docs/re/environment.md`); it refuses `C:\dev\rivellon-renewed\dd-steam-clean`.
- **`C:\dev\rivellon-renewed\dd-steam-clean` is write-protected** for the Windows user (deny ACL: write data, append, attributes, delete; set with .NET `Set-Acl` – `icacls … /deny …:(W)` also denies reading): reading and `robocopy` from it work, copies are writable; a game started there by mistake cannot write. Lift it only to refresh the reference install: `icacls C:\dev\rivellon-renewed\dd-steam-clean /remove:d <user>`.
- **Never-started copy for first-start tests** (`C:\dev\rivellon-renewed\dd-test-first`): `robocopy C:\dev\rivellon-renewed\dd-steam-clean C:\dev\rivellon-renewed\dd-test-first /MIR` (fast after the first time, removes everything the game wrote), then dgVoodoo2's `MS\x86\DDraw.dll`, `D3DImm.dll`, `dgVoodooCpl.exe`, `dgVoodoo.conf` from `C:\dev\rivellon-renewed\downloads\dgvoodoo2_87_8\x` (without the mod set `[GeneralExt] FullscreenAttributes = fake` yourself), optionally `Install-DdMod -ResetIni`. Of the state of the 2026-10-25 black-screen sighting, `C:\dev\rivellon-renewed\dd-test-fresh-oct25` keeps the 62 files that differ from `dd-steam-clean`; copy that folder and put them on top to rebuild it.
- `Uninstall-DdMod -GameDir <copy>` – removes `winmm.dll` (only if it is the loader), `RivellonRenewed.asi`, `RivellonRenewed\fonts\` and **all logs** (`RivellonRenewed.log`, `RivellonRenewed.prev.log`, `RivellonRenewed\logs\`; also leftover `ddmod*` files) – copy the logs to `C:\dev\rivellon-renewed\screenshots` first if they are still needed.
- `Set-ModIniValue -Path <copy>\RivellonRenewed.ini -Section … -Key … -Value …` – changes one INI value.
- `Set-DgVoodooProfile -GameDir … -Adapter 1 [-Watermark]`, `Set-DivConfig -GameDir … -Width … -Height …`.

**Log level:** `LogLevel=debug` in `RivellonRenewed.ini` logs every key-down and character message, focus change, sent window message, change of the pause (`docs/re/input.md`), game font creation, `.fnt` file open and the characters each GDI font rasterizes. While a test round runs, all working copies stay on `debug`; when it ends, back to `info`.

## Automated start test (`tools/testrun/Start-GameTest.ps1`)

Starts the game from a working copy, takes screenshots of the game window to `C:\dev\rivellon-renewed\screenshots` (never committed), closes the game and prints `RivellonRenewed.log`.

```powershell
# menu check without intro, two screenshots at 15 s and 25 s
.\tools\testrun\Start-GameTest.ps1 -GameDir C:\dev\rivellon-renewed\dd-test -NoIntro -Seconds 15 -Count 2 -Interval 10
# skip the intro with Esc
.\tools\testrun\Start-GameTest.ps1 -GameDir C:\dev\rivellon-renewed\dd-test -PressEscapeAt 4,8,12,16,20 -Seconds 6 -Count 4 -Interval 7
# both working copies
foreach ($dir in 'C:\dev\rivellon-renewed\dd-test', 'C:\dev\rivellon-renewed\dd-test-en') {
    Install-DdMod -GameDir $dir
    .\tools\testrun\Start-GameTest.ps1 -GameDir $dir -NoIntro -Seconds 15
}
```

- Full screen by default, as players run it (`dgVoodoo.conf` untouched, so `[DgVoodoo] FullScreen` of the mod decides borderless or exclusive); `-Windowed` temporarily sets `FullScreenMode = false` in `dgVoodoo.conf`.
- `-NoIntro` temporarily switches the movies at the start off, `-Intro` on: `[Display] StartupLogo` = `never` or `1` in `RivellonRenewed.ini` (added for the run if the key is missing, then put back), and for runs without the mod `startup logo` in `config.div` and, with `-Intro`, in `config.lcl` where present. Without either switch the mod's default plays the logo. The marker `RivellonRenewed\intro-shown.txt` is put there for every run, so the mod does not play a missed intro; `-FirstIntro` leaves it as it is (delete it to see the intro, run again to see that it stays away; the copy's own `startup logo` must be 0). If `init.cfg` is missing in the copy, every start is a "first start" with the intro, because the script puts the run markers back. `-PressEscapeAt` posts Esc at the given seconds.
- `-PostKeyAt` posts `-PostKeyVk` (default F3, no modifiers) to the game window – no real input, safe while someone else uses the PC; enough for a modifier-less hotkey.
- `-PressHotkeyAt` types the `-HotkeyVk` chord (default Ctrl+Shift+F3) as real input via `SendInput` – only if the game window could be brought to the foreground, otherwise it reports "NOT sent".
- `-Steps` runs an input script instead of the timed screenshots (`wait`, `mouse`, `click`/`rclick`/`dclick`, `press` (left button held), `drag` (from one point to another), `key`, `hold`, `down`/`up` (only the key-down or key-up), `chord` (e.g. `chord Ctrl+Shift+F2`), `type`, `shot`, `state` (window style, size, focus), `alttab`, `refocus` (back like a taskbar click), `exec <script> [args]` (runs a PowerShell script, e.g. a memory test aid, with positional arguments – no input); syntax at the top of the script). Held keys repeat their key-down like a real keyboard. The script stops at the first step that cannot reach the game window.
- `-PressHotkeyAt` and `-Steps` are real input – **only when the human has said the PC is free**; nobody touches mouse or keyboard during the run.
- Restores `dgVoodoo.conf`, `config.div` (with `-NoIntro`) and the run markers `init.cfg`/`sinfo.000` afterwards, so the "not correctly terminated" dialog does not appear next time; if it appears anyway, the script answers **No**.
- Reports an early exit (crash) with its exit code; crash details: Windows event log, Application, event ID 1000.
- Captures **only the game's own window**; no game window, no shot (rule 11). An all-black `PrintWindow` picture is saved anyway, with `-BLACK` in the file name and "all black" in the Method column.

**Judging screenshots:** the Read tool shows 2560×1440 images downscaled, which fakes glyph defects in small text – judge text details only from full-resolution crops (System.Drawing in PowerShell, output to the scratchpad).

## Font comparison sheets (`ddmod_fontpreview`, rule 12)

`build/Release/ddmod_fontpreview.exe --out C:\dev\rivellon-renewed\screenshots\fonts\<name>.png [--bg R,G,B]` plus entries (usage at the top of `tools/fontpreview/main.cpp`):
- `--fnt`, `--gdi`, `--ttf`, `--pixel`, `--smooth` – sample lines per source; `--overview <dir> <scale>`; `--charsheet <fnt> <scale> <threshold%> <label>`.
- `--symbols <dir> <scale>` – every non-letter slot per `.fnt` (finds symbol glyphs).
- `--scene <spec.txt>` – real game lines on a screenshot crop per candidate, drawn like the mod; spec format at the top of `tools/fontpreview/scene.cpp`; specs hold game text → scratchpad only.
- `--arrows` – option arrow variants on a screenshot crop.
- `--labels <text.cmp> …` – width of every menu label in the original and the menu face; prints game text → scratchpad only.

Renders with the overlay's text code; game `.fnt` files are read from a working copy (copies only in the scratchpad).

## README banner (`tools/banner/New-Banner.ps1`)

Renders the banner from the bundled Uncial Antiqua; Windows PowerShell 5.1, deterministic (same bytes on every run). README: `-Out docs\images\banner.png -Height 400 -Transparent`; social preview (1280×640 on dark stone, upload by hand under Settings → Social preview): `-Out docs\images\social-preview.png`.
