# Game version 1.0062A

Steam and GOG ship `div.exe` FileVersion `1, 0, 0, 62` (= 1.0062A). It is based on the 1.0029A code base (the 1.0034A source was never archived, says OGDB: `patch-134.md`): widescreen and Windows 7 adjustments, but not all 1.0034A fixes. Savegames are not compatible with 1.0034A (`patch-134.md`).

## Hashes (identical in the German, English and French Steam installation and on the Deck; Russian below)

| File | Size (bytes) | SHA-256 |
|---|---|---|
| div.exe | 2 461 696 | `CD9F7A07C7A605C21052B3517346C7A63083063FB491276A3E4C9836C9B42A67` |
| configtool.exe | 280 576 | `053B19740948523FD5F785750BCD1771E8017A94A064F9AE203E5ED6AF339419` |
| DivDialogSystem.dll | 95 232 | `10C16C63B8881DD47160CD9DC876831EC9141C7A985C186AADF22499832C747C` |
| OsirisDLL.dll | 356 352 | `7D5F9E81F4E8C310C0FAF8FFA34E9872BFA2B07CA28E62C17E6E90412F6A0F95` |
| slash1.dll | 339 456 | `B2590BFE86956F142560558691BEBC489C4F3C0D761C3CEFCD8F75DEBD2EF3A5` |
| binkw32.dll | 357 939 | `65D87646770FA871A58D9D27CDFB5A1AD991DD64900F0EA35B0678457C902D41` |
| fmod.dll | 127 488 | `1DF3354B63EC6668A4831FCD02D12F36A6E4707435505F5C55DAD2F4AB62EEE9` |

`src/game/exe.cpp` (`kKnownBuilds`) knows this `div.exe` as "1.0062A (Steam)"; one set of signatures covers DE, EN and FR.

**Russian Steam version – a different build:** `div.exe` FileVersion `1, 0, 0, 61` (1.0061), linker timestamp 2012-08-01, 2 892 032 bytes, SHA-256 `90599AC1C2F9CC48BF83AEDB9850BA5B487B487E286D3B26C6E7967F0D928E68`, `.text` 2 564 547 bytes, same image base. Also different: `configtool.exe` (`D55DD8145C7270D714A6D9BF4B0F8190BCC7DBDDA5895D50A2B0719D7F2711E1`), `NlsGer.dll`; extra `NlsRus.dll`, `rttmText.dll`/`.dic`/`.tab` (probably what the `rttm on` key belongs to, `config-files.md`). `DivDialogSystem.dll`, `OsirisDLL.dll`, `slash1.dll`, `binkw32.dll` and `fmod.dll` are the same as in 1.0062A. The mod treats the EXE as unknown (no fixed-address fallbacks); signatures must be checked against it one by one: 3 of the mod's 57 match (v0.03), its `.text` is 21 % larger.

**GOG (offline installers 2.0.0.21, English and Russian, compared file by file):** both hold the same `div.exe`, FileVersion 1.0062, 2 461 696 bytes, linker timestamp 2013-04-16, SHA-256 `404C957666DB7D63C8B9181F8B62B445478C607777641CC225D23474D8E9CBF5`. It differs from Steam's in 8 bytes (two build dates and the PE checksum); `.text`, `.data` and `.rsrc` are identical, all 57 signatures match at the same addresses. So it stands in `kKnownBuilds` as verified, with the same fixed-address fallbacks.
- Other libraries: `OsirisDLL.dll` 760 832 bytes, 2012-03-08 (`771EA9A90AF6118E2EB5B60CC62E9B0AC9B7FAB8032B6ABC137E7523014C0C06`), the same 49 exports as Steam's; `DivDialogSystem.dll` (`AA1ED27B268643E72E8553CA43B87B5E9F32D37740726B54C1C0449122AF3A87`) differs only in 10 bytes, dates and checksum. The renderer DLLs, Bink, FMOD and the story file are Steam's.
- **Russian on GOG = the international 1.0062A with the Russian data;** texts, dialogs, `voice.cmp`, fonts and `global.cmp` are the same files as in Steam's Russian edition.
- GOG sells German, English, French and Russian, each as an installer of its own; German and French were not compared. The mod runs with the English and Russian files (T1.92-D, on the Deck over the Steam folder): the same hooks as with Steam's `div.exe`, the corrected story survives saving and loading with GOG's `OsirisDLL.dll`, and such saves load on Steam's files too. That DLL reads the story more slowly (about 0.7 s against 0.25 s). A real GOG installation was not tested.

## PE header of `div.exe`

- Linker 9.00 (VS 2008), timestamp 2013-04-19, runtime `MSVCR90.dll`.
- Image base `0x00400000`, relocations stripped, no ASLR → addresses are the same on every start (rule 8 still applies).
- One executable section `.text` (VA `0x1000`, 2 116 459 bytes mapped; file offset = VA − `0x400000` − `0xC00`); `.rdata` at VA `0x606000` (file `0x205000`), `.data` at VA `0x649000`.
- Large Address Aware **not** set → max. 2 GB address space without the 4GB patch.

## Language versions (Steam)

Working copies: `C:\dev\rivellon-renewed\dd-test` (DE), `dd-test-en`, `dd-test-fr`, `dd-test-ru` – set up alike (dgVoodoo2, 2560×1440, `startup logo 0` except DE, Rivellon Renewed). DE, EN and FR share `div.exe`, DLLs, graphics, sounds, videos and `fonts/`; they differ only in:

| File | German | English | French |
|---|---|---|---|
| `config.lcl` | `language 2` | `language 1`, plus `debug on` (no effect, `config-files.md`) and `startup logo 0` (as shipped – the English copy plays no intro, the German one does) | `language 3`, plus `debug on`; intro on |
| `keylist.txt` | German comments | English comments (bindings identical) | same file as German |
| `dd_manual.pdf`, `Story.pdf` | German | English | French manual; no `Story.pdf` |
| `dat/<Language>/itemgen.cmp` | `dat/German/` | `dat/English/` | `dat/French/` |
| `localizations/<language>/` | `hints.txt`, `mono.cmp`, `skills.txt`, `text.cmp`, `voice.cmp` (171 MB) + dialog files **per player gender** in `male/`, `female/` and `dlg.v2/Male`, `dlg.v2/Female` | the same five files (`voice.cmp` 161 MB) + **one** set of dialog files (no gender split) | the same five files (`voice.cmp` 166 MB) + dialog files per gender in `Male/`, `Female/` (no `dlg.v2`) |

**Russian:** built on the German slot – `config.lcl` says `language 2` (no `debug on`), the texts are in `localizations/german/` and `dat/German/` (Russian content, code page 1251), dialogs per gender in `male/`, `female/` (no `dlg.v2`), `voice.cmp` 271 MB. Besides the binaries above, **all 61 `fonts/*.fnt` differ** (Cyrillic bitmap fonts, larger files), plus `dat/global.cmp`, three `static/back*.tga` (menu backgrounds, 26 bytes larger) and an HTML manual in `manual/`; no `Story.pdf`.

Language matters for the dialog loader (gender folders).

**Rivellon Renewed per language (automated start, `FontHook=1`, windowed 2560×1440):**
- FR: EXE verified, all hooks and the font mode as in DE/EN, French main menu in Tahoma Bold, overlay normal. Accents are not on the main menu; they are part of the in-game check.
- RU: EXE known as "Russian edition 1.0061" (`kKnownBuilds`, best effort: no fixed-address fallbacks); input hook, overlay and GDI font hook work. The font mode signature (`FontInit`) does not match 1.0061, so the mod skips the font mode on this hash (log "Russian edition 1.0061 detected - font mode not supported, using original fonts") and the game draws its Cyrillic bitmap fonts correctly. With `use8bitfont 0` set by hand in `config.lcl`, the game creates the same 61 GDI fonts ("SimSun", weight 600, **`lfCharSet` 0 = ANSI_CHARSET**) and the Russian text comes out as Latin-1 garbage ("ÍÎÂÀß ÈÃÐÀ"): the bytes are code page 1251, GDI reads them as 1252. Replacing `lfCharSet` with `RUSSIAN_CHARSET` (204) in the font hook fixes it – main menu in correct Cyrillic Tahoma Bold; `[Fonts] Charset=auto` does this for the Russian hash (`fonts-mod.md`, `text-rendering.md` Consequences).
- **1.0062A with the Russian data** (T1.91-D): runs, and menus, dialogs and windows look the same as with 1.0061; saves of 1.0061 load, German saves show Russian dialogs. EXE hash and folder name (`german`) do not show the Russian data; without a look at the texts the default fonts show code page 1251 as 1252 (garbled) and Elven Sight's own skill text comes in German. `Renderer=gdi` with charset 1251 gives correct DejaVu Sans. All story fixes apply; the dialogs of Mardaneus (first one) and Zaknadrix are already right in the Russian data.

## Recognizing the language of the texts (`src/game/textlanguage.cpp`, `[General] TextLanguage`)

The mod reads `localizations\<folder>\skills.txt` (plain text; folder from the last `language #` in `config.lcl`, then `config.div`) before the game creates its fonts. Measured in the five known sets:

| Texts | Folder | Bytes above 0x7F among all letters | Pattern |
|---|---|---|---|
| German / English / French | `german` / `english` / `french` | 1 % / 0 % / 3 % | frequent words, 4 to 10 % of all words in the own language, none in the others |
| Russian (Steam and GOG) | `german` | 51 % | all from 0xC0 up (code page 1251) |
| Korean (AstroAnchovy's patch 1.2) | `english` | 45 % | pairs with a lead byte 0xB0–0xC8 (code page 949) |

From 25 % on the script is not Latin. Russian: the glyph renderer stays off, `Renderer=gdi` gets charset 1251. Korean and other scripts: no font change at all, as with `FontHook=0`. The skill texts go by the file the game itself reads.
