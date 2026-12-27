← [Rivellon Renewed](../README.md) · [Help](help.md)

# Configuration

Every feature of the mod has its own switch. All of them are in one text file, `RivellonRenewed.ini`, in the game folder.

## Changing a setting

Example: you want the original letters back.

1. Quit the game.
2. Open `RivellonRenewed.ini` in the game folder with a text editor (on the Steam Deck in Desktop Mode).
3. Find the section `[Features]` and in it the line `FontHook=1`.
4. Change it to `FontHook=0` and save the file.
5. Start the game.

To undo it, set the default from the tables below again. A comment above each setting in the file explains it in more detail ([the file with its defaults](https://github.com/ermerp/rivellon-renewed/blob/v0.03/config/RivellonRenewed.ini)).

This page describes v0.03. What each feature does: [v0.03](versions/v0.03.md), [v0.02](versions/v0.02.md), [v0.01](versions/v0.01.md).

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

Section `[Fixes]`. Each fix has its own switch: `1` = corrected (default), `0` = as in the game. What each one does: [v0.03](versions/v0.03.md), [v0.04](versions/v0.04.md). A game saved with a corrected story rule keeps it, also with `0` or without the mod.

Quests and story:

| What is corrected | Setting |
|---|---|
| The Broken Wheel: Pedro speaks and attacks too early | `StoryBrokenWheel` |
| The storm goes on after the talking tree's death | `StoryWeather` |
| The town crier's scene plays again and again | `StoryTownCrier` |
| Ralph's scene does not give the controls back | `StoryRalphCamera` |
| The Merchants Guild cannot be joined for gold | `StoryMerchantsGuild` |
| No saving in Zombie Jake's cellar | `StoryZombieJake` |
| Joram can be killed | `StoryJoram` |
| The key to the cellar of the Blue Boar Inn is missing | `StoryTipsixKey` |
| Dr. Elrath's key can be used up too early | `StoryElrathKey` |
| Rob's bottle vanishes when used | `StoryRobBottle` |
| Victor or Antoinette comes back for good | `StoryVictor` |
| Finnigan has almost nothing to sell | `StoryGarthTrade` |
| Smiruk's scene never ends | `StorySlasher` |
| Corinna calls the right wine bad | `StoryCorinnaWine` |
| Sir Markham speaks during the ambush | `StoryMarkham` |
| The fight at the troll bridge starts out of sight | `StoryBridgeTrolls` |
| Death in the middle of the vampire's scene | `StoryVampire` |
| The statue ignores the holy weapons after a tomb was opened | `StoryHolyWeapons` |
| The scene of Cybu's arrest never ends if a guard has died | `StoryCybuGuards` |
| The hero stays protected after breaking off the riddles of Nemris' statue | `StoryNemrisStatue` |
| The key to Nericon's garden is used up at the graveyard's gate | `GardenKey` |
| Finnigan's lockpicks vanish on the ground | `StoryFinnigan` |
| Timmy's scene starts up on the hill | `RegionTimmy` |

Dialogs:

| What is corrected | Setting |
|---|---|
| George's murderer cannot be reported to Mardaneus | `DialogMardaneus` |
| Dead end in the talk with Zaknadrix | `DialogZaknadrix` |
| Trevor pays before he has asked for proof | `DialogTrevor` |
| Malachias takes gold only once | `DialogMalachias` |
| Joram calls Mardaneus sick after the cure | `DialogJoram` |

Items, fights and movies:

| What is corrected | Setting |
|---|---|
| Items with skills change the hero's values with every save and load | `ItemSkills` |
| Taking off items with skills changes the hero's values | `ItemSkillRemoval` |
| Enemies die without a corpse and loot | `DeathAnimation` |
| Items or gold from negative numbers | `SplitNumber` |
| Stack lost when splitting is cancelled | `SplitCancel` |
| Items doubled in a pause | `PauseDuplication` |
| Resurrected enemies turn hostile and give experience again | `ResurrectedEnemies` |
| Movies end with Alt+Tab | `MovieAltTab` |
| Movies always play at full volume | `MovieVolume` |

Crashes and saves:

| What is corrected | Setting |
|---|---|
| Crash after about a hundred loads | `LoadFileLeak` |
| Crash when saving a game from patch 1.33 or 1.34 | `PatchedSaves` |
| Crash after loading a game from patch 1.34 | `VerdistisPatrol` |

One switch in this section is **off by default**, because it changes the balance:

| Feature | Setting | Default | On | What on means |
|---|---|---|---|---|
| Resistance against frost | `FrostResistance` | `0` | `1` | [spirit resistance protects against frost of weapons and traps](versions/v0.03.md#optional-resistance-against-frost), for enemies and for the hero |

## Text

| Feature | Setting | Default | Off | What off means |
|---|---|---|---|---|
| All new letters | `[Features] FontHook` | `1` | `0` | the original letters everywhere |
| Interface: tooltips, load and save dialog, character sheet, skills, trade | `[Family.Interface] Enabled` | `1` | `0` | original letters there |
| Letters, books, diary entries | `[Family.Books] Enabled` | `1` | `0` | original letters there |
| Main menu | `[Family.Menu] Enabled` | `1` | `0` | original letters there |
| Dialogs | `[Family.Dialog] Enabled` | `1` | `0` | original letters there |
| Title of the diary pages | `[Family.DiaryTitle] Enabled` | `1` | `0` | original letters there |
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
| Movies fill the screen | `[Display] FullScreenMovies` | `0` | `0` | movies stay small in the middle; `1` switches the feature on |
| Ground fog | `[Features] Fog` | `1` | `0` | no fog |
| Borderless full screen (Windows) | `[DgVoodoo] FullScreen` | `borderless` | `exclusive` | dgVoodoo2's own full screen |
| Picture keeps its proportions (Windows) | `[DgVoodoo] Scaling` | `aspect` | `stretch` | the picture fills the screen, distorted if need be |
| dgVoodoo2's logo in the corner (Windows) | `[DgVoodoo] Watermark` | `0` | `0` | no logo; `1` shows it |

More choices:

- `Resolution`: also a size such as `1920x1080`, if your monitor offers it.
- `Fog=keep`: as `config.div` says.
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
| Start banner | `[Overlay] Status` | `banner` | `off` | no banner; `always` = all the time |
| Frame rate from the start | `[Overlay] ShowFps` | `0` | `0` | hidden until you press the hotkey; `1` shows it |
| Hotkey for the frame rate | `[Keys] ToggleFps` | `Ctrl+Shift+F2` | empty | no hotkey |

- `[Overlay] BannerSeconds` (default `5`): how long the banner stays, `1` to `60`.
- `[Overlay] BannerLook` (default `game`): `game` = in the game's typefaces, `plain` = one simple line.
- `[Overlay] FontSize` (default `0`): height of the frame rate and the plain banner in pixels; `0` = from the resolution (a 60th of the screen height, 12 to 48).

How to write a hotkey: optional `Ctrl`, `Shift`, `Alt` joined with `+`, then one key, for example `Ctrl+Shift+F3`. Avoid keys the game uses itself.

## Savegame copy, logs and test aids

| Setting | Default | Meaning |
|---|---|---|
| `[General] SaveBackup` | `1` | `1` = [copies your savegames once](versions/v0.03.md#a-copy-of-your-savegames), at the first start with v0.03; `0` = no copy |
| `[General] LogLevel` | `info` | detail of the log: `debug`, `info`, `warn`, `error`, `off` |
| `[General] LogHistory` | `20` | how many older logs are kept, `0` = none |
| `[Keys] TestHotkey` | `Ctrl+Shift+F3` | writes a line to the log, to check that hotkeys work |
| `[Keys] CycleAimLead` | empty | test aid: switches `AimLead` while playing, not saved |
| `[Keys] CycleArrowSpeed` | empty | test aid: switches `ArrowSpeed` while playing, not saved |
| `[Keys] CycleRangerStep` | empty | test aid: switches the Ranger sight step the light circle uses, not saved |
