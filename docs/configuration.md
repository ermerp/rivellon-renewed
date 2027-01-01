← [Rivellon Renewed](../README.md) · [Help](help.md)

# Configuration

Every feature of the mod has its own switch. The program `RivellonRenewed.exe` shows and explains them; they are stored in one text file, `RivellonRenewed.ini`, in the game folder.

## Changing a setting

**The easy way:** click **Mod settings** at the top left of the game's main menu (also on the Steam Deck), or start `RivellonRenewed.exe` in the game folder and choose **Settings**. It explains every setting.

**By hand,** for example to get the original letters back:

1. Quit the game.
2. Open `RivellonRenewed.ini` in the game folder with a text editor (on the Steam Deck in Desktop Mode).
3. Find the section `[Features]` and in it the line `FontHook=1`.
4. Change it to `FontHook=0` and save the file.
5. Start the game.

To undo it, set the default from the tables below again. A comment above each setting in the file explains it in more detail ([the file with its defaults](https://github.com/ermerp/rivellon-renewed/blob/v0.05/config/RivellonRenewed.ini)).

This page describes v0.05. What each feature does: [v0.05](versions/v0.05.md), [v0.04](versions/v0.04.md), [v0.03](versions/v0.03.md), [v0.02](versions/v0.02.md), [v0.01](versions/v0.01.md).

## Sight, light and fighting

Section `[Sight]`, except the 3D shadows.

| Feature | Setting | Default | Off | What off means |
|---|---|---|---|---|
| Sight to the screen's edge | `Range` | `screen` | `original` | persons and monsters vanish at the original distance |
| Clicks on far persons and monsters | `Clicks` | `follow` | `original` | only those within the original sight can be clicked |
| Bow range, arrow flight, enemies' sight, the Wizard's swap | `Combat` | `screen` | `original` | all of them as in the game |
| Arrows aim ahead | `AimLead` | `skill` | `off` | arrows fly to where the target stood |
| Faster arrows | `ArrowSpeed` | `skill` | `100` | the game's speed |
| Larger light circle | `LightCircle` | `screen` | `original` | the original size in pixels |
| Ranger sight widens the light | `RangerSight` | `skill` | `original` | the skill and its text as in the game |
| Light at north walls | `InsideFloor` | `screen` | `original` | the light can go out there |
| Persons on the minimap | `Minimap` | `screen` | `original` | only persons within the original sight |
| Larger uncovered area | `Reveal` | `screen` | `original` | the shroud lifts as in the game |
| Walk up before talking | `TalkDistance` | `3` | `original` | the dialog opens at once from any distance |
| 3D shadows | `[Features] Shadows` | `1` | `0` | the light shines through walls |

More choices:

- `Range=original` also takes the larger sight away from `Clicks`, `Combat` and `Minimap`; they build on it.
- `AimLead`: `skill` = better with each step of Elven Sight, `extra` = only for the flight time beyond the original reach, `full` = for the whole flight time (stronger than the original).
- `ArrowSpeed`: `skill` = +20 % per step of Elven Sight, or a fixed percentage from `100` to `200`.
- `TalkDistance`: the distance in tiles, `1` to `20`.
- `RevealHeight` – how far the shroud lifts up and down: `aspect` (default) = in the screen's proportion, `edge` = to just inside the screen's edge, `round` = as far as sideways. Never farther up and down than sideways.
- `Shadows=keep`: as the game saved it (`slashed-d3d6.cfg`).
- If you change "3D shadows" in the game's performance settings, the mod stores your choice in `Shadows`.

## Bug fixes

Section `[Fixes]`. Each switch: `1` = corrected (default), `0` = as in the original. **All of them, with their switches: [All fixed bugs](fixed-bugs.md).** A game saved with a corrected story rule keeps it, also with `0` or without the mod.

## Text

| Feature | Setting | Default | Off | What off means |
|---|---|---|---|---|
| All new letters | `[Features] FontHook` | `1` | `0` | the original letters everywhere |
| Interface: tooltips, load and save dialog, character sheet, skills, trade | `[Family.Interface] Enabled` | `1` | `0` | original letters there |
| Letters, books, diary entries | `[Family.Books] Enabled` | `1` | `0` | original letters there |
| Main menu | `[Family.Menu] Enabled` | `1` | `0` | original letters there |
| Dialogs | `[Family.Dialog] Enabled` | `1` | `0` | original letters there |
| Title of the diary pages | `[Family.DiaryTitle] Enabled` | `1` | `0` | original letters there |
| Original letters with Russian, Korean and other scripts | `[General] TextLanguage` | `auto` | `folder` | the language is taken from the folder's name, as in v0.03 |
| Shorter label for a long German menu entry | `[Fonts] ShortLabels` | `1` | `0` | the game's text, which runs over the arrows |

The look of each kind of text, in its `[Family.…]` section:

| Setting | Meaning | Interface | Books | Menu | Dialog | DiaryTitle |
|---|---|---|---|---|---|---|
| `Face` | typeface and its file | Marcellus SC | Fondamento | Uncial Antiqua | DejaVu Sans Condensed | Almendra SC |
| `Weight` | `100` to `900` | `600` | `400` | `600` | `700` | `600` |
| `LineHeight` | percent of the original, `50` to `300`, or `auto` | `100` | `auto` | `100` | `100` | `100` |
| `Effects` | `1` = gloss and shading like the originals, `0` = plain color | – | – | `1` | – | `1` |
| `TopFit` | room for accents: `lower`, `squeeze`, `fit`, `none` | – | – | `lower` | – | `lower` |
| `Arrows` | arrows on the options pages: `own`, `original` | – | – | `own` | – | – |

`Face` is written as `typeface @ file`, for example `Fondamento @ RivellonRenewed\fonts\Fondamento-Regular.ttf`. Letters a typeface does not have keep the original letter.

For all texts, in `[Fonts]`:

| Setting | Default | Values |
|---|---|---|
| `Spacing` | `font` | space between letters: `font` = the typeface's own, `game` = as the game does, `gap` = the game's plus one pixel where letters touch |
| `Renderer` | `glyphs` | `glyphs` = new letters per kind of text, `gdi` = one Windows-style font for all texts |
| `Raster` | `own` | who draws the letters: `own` = the mod, `gdi` = Windows |
| `Chain` | DejaVu Sans Condensed | font of the banner and, with `Renderer=gdi`, of all texts |
| `GameFontSize` | `100` | size in percent, `50` to `300`; only with `Renderer=gdi` |
| `Colors` | `original` | `original` or `game`; only with `Renderer=gdi` or a translation with Windows fonts of its own (Korean) |
| `Charset` | `auto` | `auto`, `1252` or `1251` (Cyrillic); only with `Renderer=gdi` |

## Picture and movies

| Feature | Setting | Default | Off | What off means |
|---|---|---|---|---|
| Resolution chosen by the mod | `[Display] Resolution` | `auto` | `config` | the size set in the game's configuration tool |
| Limit for `auto` in lines | `[Display] AutoMaxHeight` | `1080` | `0` | no limit, the monitor's own resolution |
| Sharp picture with display scaling (Windows) | `[Display] DpiAware` | `1` | `0` | Windows enlarges the picture, which gets blurred |
| Movies fill the screen | `[Display] FullScreenMovies` | `1` | `0` | as in the original: small in the middle at the start, later ones by switching the screen to 640×480 |
| Larian logo at every start, the intro after it once | `[Display] StartupLogo` | `1` | `0` | as in the original: the English edition plays neither |
| Ground fog | `[Features] Fog` | `1` | `0` | no fog |
| Borderless full screen (Windows) | `[DgVoodoo] FullScreen` | `borderless` | `exclusive` | dgVoodoo2's own full screen |
| Picture keeps its proportions (Windows) | `[DgVoodoo] Scaling` | `aspect` | `stretch` | the picture fills the screen, distorted if need be |
| dgVoodoo2's logo in the corner (Windows) | `[DgVoodoo] Watermark` | `0` | `0` | no logo; `1` shows it |

More choices:

- `Resolution`: also a size such as `1920x1080`, if your monitor offers it.
- `Fog=keep`: as `config.div` says.
- `StartupLogo=1`: the intro plays at the very first start of the game, or at the first start with the mod if your edition left it out until then. The mod remembers that in `RivellonRenewed\intro-shown.txt`.
- `StartupLogo=never`: neither logo nor intro at the start, in any edition. Esc or a click skips each of them, too, and "Play intro" in the main menu always works.
- If you change fog in the game's picture settings, the mod stores your choice in `Fog` when the game exits.
- `keep` for the three dgVoodoo2 settings: the mod leaves the option to `dgVoodooCpl.exe`.

## Mouse and keyboard

| Feature | Setting | Default | Off | What off means |
|---|---|---|---|---|
| Small walking circle | `[Movement] WalkRadius` | `225` | `original` | the circle grows with the resolution |
| Double click to run | `[Movement] DoubleClickRun` | `1` | `0` | a double click walks |
| F10 and Alt do not freeze the game | `[Features] BlockMenuKey` | `1` | `0` | both can stop the game until the next click |
| Keys repeat in text fields | `[Features] KeyRepeat` | `1` | `0` | once per press, when released |
| The mod's keyboard input | `[Features] InputHook` | `1` | `0` | also switches off the double click, `BlockMenuKey`, `KeyRepeat` and the hotkeys |

- `[Input] RepeatDelay` (default `300`): wait before the first repeat in milliseconds, `100` to `2000`.
- `[Input] RepeatRate` (default `15`): repeats per second, `1` to `50`.
- `windows` for either: the keyboard settings of Windows.

## Banner, frame rate and hotkeys

| Feature | Setting | Default | Off | What off means |
|---|---|---|---|---|
| Banner and frame rate altogether | `[Features] Overlay` | `1` | `0` | neither can be shown |
| Start banner in the main menu, until a game begins | `[Overlay] Status` | `banner` | `off` | no banner and no buttons; `always` = all the time |
| Buttons below the banner: the mod's settings, a new version | `[Overlay] MenuButtons` | `1` | `0` | no buttons; the banner goes after `BannerSeconds` |
| Frame rate from the start | `[Overlay] ShowFps` | `0` | `0` | hidden until you press the hotkey; `1` shows it |
| Hotkey for the frame rate | `[Keys] ToggleFps` | `Ctrl+Shift+F2` | empty | no hotkey |

- `[Overlay] BannerSeconds` (default `5`): how long the banner stays without the buttons, `1` to `60`.
- `[Overlay] BannerLook` (default `game`): `game` = in the game's typefaces, `plain` = one simple line.
- `[Overlay] FontSize` (default `0`): height of the frame rate and the plain banner in pixels; `0` = from the resolution (a 60th of the screen height, 12 to 48).

How to write a hotkey: optional `Ctrl`, `Shift`, `Alt` joined with `+`, then one key, for example `Ctrl+Shift+F3`. Avoid keys the game uses itself.

## Savegame copy, logs and test aids

| Setting | Default | Meaning |
|---|---|---|
| `[General] SaveBackup` | `1` | `1` = `RivellonRenewed.exe` copies your savegames before it installs or updates the mod, to `savegames-backup-v<version>`; without the program the mod itself [copies them once](versions/v0.04.md#a-copy-of-your-savegames), at the first start with a version that changes rules in your saves (the last one was v0.04); `0` = no copy |
| `[General] SaveBackupMaxMB` | `2048` | upper limit of that copy in MB: above it only the newest saves are copied, always whole ones, at least one; `0` = no limit |
| `[General] UpdateCheck` | `1` | `1` = the game and `RivellonRenewed.exe` ask GitHub at their start for a new version. The game never waits for the answer; a new version gets a button below the start banner in the main menu, which ends the game and opens `RivellonRenewed.exe`. Only the name and version of the mod are sent. `RivellonRenewed.exe` downloads and installs the new version when you choose that in its menu. `0` = never asks; the game does not ask with `[Overlay] Status=off` either |
| `[General] ProgramLanguage` | `auto` | language of `RivellonRenewed.exe`: `auto` = that of Windows if the program speaks it, else English; `en`, `de`, `fr` |
| `[General] LogLevel` | `info` | detail of the log: `debug`, `info`, `warn`, `error`, `off` |
| `[General] LogHistory` | `20` | how many older logs are kept, `0` = none |
| `[Keys] TestHotkey` | `Ctrl+Shift+F3` | writes a line to the log, to check that hotkeys work |
| `[Keys] CycleAimLead` | empty | test aid: switches `AimLead` while playing, not saved |
| `[Keys] CycleArrowSpeed` | empty | test aid: switches `ArrowSpeed` while playing, not saved |
| `[Keys] CycleRangerStep` | empty | test aid: switches the Ranger sight step the light circle uses, not saved |
