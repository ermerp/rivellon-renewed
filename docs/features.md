# Features and settings

What each feature of Rivellon Renewed does, where it works, and which settings in `RivellonRenewed.ini` change it. The short list is in the [README](../README.md#features); every setting is explained by the comment above it in `RivellonRenewed.ini` (also in [config/RivellonRenewed.ini](../config/RivellonRenewed.ini)). Change the file while the game is not running.

## Text in vector faces

The game draws its texts with bitmap letters made for 800×600; at today's resolutions they are tiny and hard to read. The mod gives the game's own font objects new letters drawn from vector faces at the size the game asks for, so the layout of menus, books and dialogs stays the game's. Each kind of text keeps its character: the menu's decorated capitals in Uncial Antiqua (with the original gloss and texture), the diary title in Almendra SC, the interface in Marcellus SC, books and letters in Fondamento (with a slightly wider line pitch, pages re-flow), NPC dialogs in DejaVu Sans Condensed Bold. The letters are drawn by the mod's own rasterizer from the bundled fonts, so Windows and the Steam Deck show the same pixels; no installed system font is used.

- Off: `[Features] FontHook=0` (all original letters) or `Enabled=0` in one `[Family.*]` section (only that kind of text).
- Faces, weight and line height per kind of text: `[Family.Interface]`, `[Family.Books]`, `[Family.Menu]`, `[Family.Dialog]`, `[Family.DiaryTitle]`.
- Letter spacing: `[Fonts] Spacing`. A long German menu label is shortened so it does not run over the arrows: `[Fonts] ShortLabels`.
- The Russian edition keeps its original Cyrillic letters.

## Resolution without a configuration tool

The game normally runs in the size set with its configuration tool (`configtool.exe`), which offers only a few old sizes. The mod picks the largest display mode of the main monitor up to 1080 lines in the monitor's aspect ratio (on the Steam Deck 1280×800) and tells the game at start-up; `config.div` is never changed. The game does not scale its picture: a higher resolution shows more of the world with smaller figures, which is why the default stops at 1080 lines.

- `[Display] Resolution`: `auto`, `config` (as the configuration tool set it) or a size such as `1920x1080`. `[Display] AutoMaxHeight`: the limit for `auto` (`0` = the monitor's own resolution).

## Full-screen movies

The intro and story movies are 640×480 and normally play small in the middle of the screen. With `[Display] FullScreenMovies=1` the game switches to 640×480 while a movie plays, so it fills the screen (4:3 with black bars at the sides), and back afterwards. Off by default: the desktop can flash during the switch.

## Borderless full screen (Windows, dgVoodoo2)

With [dgVoodoo2](https://github.com/dege-diosg/dgVoodoo2) installed (the setup does it), the game runs in a frameless window the size of the screen: Alt+Tab switches fast and the game comes back in full screen. The mod sets three dgVoodoo2 options in `dgVoodoo.conf` at every start; nothing else in that file is touched. On the Steam Deck dgVoodoo2 is not used.

- `[DgVoodoo] FullScreen`: `borderless` or `exclusive`. `[DgVoodoo] Scaling`: `aspect` or `stretch`. `[DgVoodoo] Watermark`: dgVoodoo2's logo in the corner, off by default. `keep` leaves an option to `dgVoodooCpl.exe`.

## F10 and Alt no longer freeze the game

In a game window with a frame (windowed, or after Alt+Tab from exclusive full screen), F10 or a lone Alt press opens Windows' hidden window menu and the game stops until the next click. The mod hands both keys to the game as normal keys. Alt+Tab, Alt+F4 and Alt+Enter keep working.

- `[Features] BlockMenuKey=0` turns it off.

## Key repeat in text fields

In the original, Backspace, Delete and the arrow keys in text fields (such as a save name) act only when released and only once per press. With the mod they act when pressed and repeat while held.

- `[Features] KeyRepeat`; speed: `[Input] RepeatDelay` and `RepeatRate` (or `windows` for the keyboard settings of Windows).

## Walking and running with the mouse

Holding the left mouse button makes the hero walk while the cursor is near the screen center and run beyond. The game sizes that circle by the screen height (3/8 of it), so at 1920×1080 the hero walks within 405 pixels – far more of the world than at 800×600. The mod uses a fixed 225 pixels, the game's circle at 800×600. A double click on the ground makes the hero run there; a single click still walks.

- `[Movement] WalkRadius` (`original` = the game's circle), `[Movement] DoubleClickRun`.

## The hero sees to the screen's edge

The game hides persons and monsters farther from the hero than his sight – 12 to 14 tiles at the start, about the half width of an 800×600 screen. At today's resolutions people vanish in the middle of the screen. The mod adds the screen's half width beyond 800 pixels plus two tiles to the sight (30 tiles at 2560×1440, 20 at 1920×1080), so everyone on screen stays visible and fades out just beyond the edge. Sight bonuses (Elven Sight, Ranger sight, items) keep their size in tiles. Walls still block the view, and what NPCs see for story events (greeting the hero, scripted reactions) stays as in the game. Persons visible beyond the original sight can be clicked (attack, talk) like any other.

In the game a bow reaches as far as its user sees – Elven Sight, a Ranger skill, was the bow's range. So the hero's bow now reaches what he sees, and Elven Sight still adds its tiles. To keep the balance, an enemy sees the hero farther in the same proportion – it notices him, attacks and shoots from there: a monster that saw 8 tiles against the hero's 12 sees him at 28 against his 42 at 2560×1440. Friendly NPCs notice the hero as before, and monsters among themselves see as before. A Survivor sneaking with his special move (right click: he crouches and walks at half speed) is seen by enemies with their own sight, cut to a half by day and a quarter at night as in the game – the levels and story scenes were made for those ranges. Embrace Shadows needs no change: it hides the hero from enemies at any range.

In the game an arrow flies a fixed distance – about 32 tiles across the screen, 14 up or down – toward the spot where its target stood when the bow was released. With the longer reach, arrows now fly until they reach their target. The hero's arrows also grow with his Elven Sight: without the skill they aim ahead of a walking target only for the flight time beyond the original reach (a far shot hits about as often as a shot at the original range did) and fly at the game's speed; each step of Elven Sight makes them 20 % faster and aims further ahead, up to twice the speed and the full lead at step 5. Enemy archers get the longer reach only – they aim and shoot as in the game. Elven Sight's text in the skill window says so: for each step the total sight bonus (the game's text gives only that step's addition and, in German, calls it a factor) and how much faster and better the hero's arrows fly (German, English, French; other languages keep the game's text). Saves keep the game's own text.

The light circle around the hero – inside, and outside in the evening and at night – has its size fixed in the game's code for 800×600 (180 to 220 pixels inside, 220 to 320 outside), so at today's resolutions it shrinks to a small spot. It now grows with the screen height (2.4 times at 1440 lines, 1.8 times at 1080) and covers the same share of the screen's height as in the original; it still fades in and out as in the game. Ranger sight, which in the game adds one tile of sight per step – next to nothing against today's larger sight – now also widens the circle with each step by about 7 % (to 136 % at step 5), as much as the step widens the patch of shroud he lifts; its text in the skill window shows the total sight bonus and the circle's growth for each step (German, English, French). At today's screen heights the game counted the dungeon floor near a north wall as outside – the circle went out there, or the floor turned red-brown, even without the mod; the floor now counts as inside as it did on an 800×600 screen.

In the game a click on a friendly person opens the dialog at once, wherever it stands – the short original sight kept that close; with the larger sight the hero would talk across the screen. Beyond three tiles he now goes up to the person first – walking when he starts close, running from farther, following it if it walks – and the dialog opens when he stands next to it. Greetings, trade and story dialogs start as in the game; a new click on the way cancels.

The Wizard's special move swaps places with any creature he sees – a right click on a person or animal; the game asks only for a free path, not for a distance, so it reaches whoever is drawn. With the larger sight that is the whole screen, as "any creature he sees" meant on an 800×600 screen. With `[Sight] Combat=original` it keeps the original reach: a person beyond the original sight is refused with the game's own line "I can't do that here".

The minimap marks every person within the hero's sight, so it lost the persons the larger sight shows on screen. It now uses the same larger sight. As in the game, it does not ask whether walls are in the way, so it also marks persons inside houses, under the black shroud and a little beyond the top and bottom of the screen.

The black shroud over unexplored land lifts around the hero as he walks, as far as his sight reaches – sized for 800×600 like the light circle, so only a small patch cleared at today's resolutions. It now grows with the screen height like the light circle (2.4 times at 1440 lines) and reaches about the circle's edge to the sides; up and down it reaches less, in the screen's proportion, where the game's shape would reach beyond the screen's edge. Elven Sight and Ranger sight still widen it, as in the game.

- `[Sight] Range` (`original` = as in the game), `[Sight] Clicks` (`original` = clicks only within the original sight), `[Sight] Combat` (`original` = bow range, arrows, enemy sight and the Wizard's swap as in the game), `[Sight] AimLead` (`skill` default = by Elven Sight, `extra` = only beyond the original reach, `full` = by the whole flight time – stronger than the original, `off` = no aiming ahead), `[Sight] ArrowSpeed` (`skill` default = +20 % per Elven Sight step, or a percentage 100–200), `[Sight] LightCircle` (`original` = the light circle's original size), `[Sight] RangerSight` (`original` = Ranger sight and its text as in the game), `[Sight] InsideFloor` (`original` = the dungeon floor near north walls as in the game), `[Sight] TalkDistance` (tiles, default 3; `original` = the dialog opens at once from any distance), `[Sight] Minimap` (`original` = persons within the original sight), `[Sight] Reveal` (`original` = the shroud lifts as in the game), `[Sight] RevealHeight` (`aspect` default = up and down in the screen's proportion, `edge` = to just inside the screen's edge, `round` = as far as sideways; never farther up and down than sideways).

## Ground fog

Steam ships the game with ground fog switched off in `config.div`. The mod switches it on at every start; if you change fog in the game's picture settings, the mod stores your choice in `RivellonRenewed.ini` when the game exits.

- `[Features] Fog`: `1` on, `0` off, `keep` as `config.div` says.

## 3D shadows

Without the game's "3D shadows" option walls cast no shadow, and the hero's light circle shines through them into the next room – more visibly since the circle grows with the screen. The option is off in a fresh install on the Steam Deck. The mod switches it on at every start; if you change "3D shadows" in the game's performance settings, the mod stores your choice in `RivellonRenewed.ini`.

- `[Features] Shadows`: `1` on, `0` off, `keep` as the game saved it (`slashed-d3d6.cfg`).

## Fixed: item skills on loading

Items can carry the skills Elven Sight, Ranger sight or Antimagic. In the game every save followed by a load adds their bonus to the hero's base sight or resistances once more, for good; a broken item can lower them instead when the hero has learned the same skill himself. With the mod, loading keeps the values as they were saved. Values that are already wrong in an old save stay as they are – they cannot be told apart from real bonuses.

- `[Fixes] ItemSkills`: `1` fixed, `0` as in the game.

## Fixed: taking off items with skills

Putting on a bow with Elven Sight and taking it off again left the hero with more sight each time, or with less once he had learned the skill to the top; Antimagic took resistances away in the same way. With the mod an item takes back exactly what it gave. Values that are already wrong in an old save stay as they are.

- `[Fixes] ItemSkillRemoval`: `1` fixed, `0` as in the game.

## Fixed: enemies that die without a corpse

In the game an enemy killed by a blow that also stuns it can stay in the death pose for good, without a corpse and loot, or become a corpse only much later. With the mod the death animation just waits for the stun to end and then runs on normally. Frost deaths, as players call them, belong here when the frost comes with a stun.

- `[Fixes] DeathAnimation`: `1` fixed, `0` as in the game.

## Fixed: exploits

Ways to create items, gold or experience out of nothing are closed. Each fix has its own switch in `[Fixes]` of `RivellonRenewed.ini`: `1` fixed (default), `0` as in the game.

- `SplitNumber`: splitting a stack or offering gold accepts only numbers from 1 to the size of the stack; a negative number created items.
- `SplitCancel`: a stack dropped onto a container with Ctrl goes back to its place when the split window is cancelled, instead of getting lost.
- `PauseDuplication`: an item dropped while the game is paused is moved once, also when a menu is opened before the pause ends.
- `ResurrectedEnemies`: enemies the hero has brought back to life stay on his side when he walks away, and give no experience a second time.
- `MovieAltTab`: a movie goes on after Alt+Tab. Esc still skips the movies the game lets you skip.
## Fixed: movies at full volume

The intro and the story movies always played at full volume, whatever the sound options say. With `[Fixes] MovieVolume=1` (default) they follow the loudest of the four volume sliders: a movie has speech, music and effects in one track, so it is silent only when all four are at 0. `0` as in the game.

## Fixed: faults in the story

The game's quests run on story rules, and a few of them are faulty. The mod corrects these rules while the game loads a story – for a new game and for a running one; no file of the game and no save is changed by that. Larian corrected these rules, all but that of Tipsix' key, in patch 1.34, which the Steam and GOG versions do not have. Each fix has its own switch in `[Fixes]` of `RivellonRenewed.ini`: `1` fixed (default, except for Garth), `0` as in the game. A game saved with a corrected rule keeps it, also without the mod.

- `StoryBrokenWheel`: Pedro in the sewers waits until the hero has the clue their talk needs. Before, he attacked after an empty talk and the quest of the Broken Wheel could not be solved any more.
- `StoryWeather`: the storm around the talking tree ends with the tree. A storm that already goes on in an old save stays.
- `StoryTownCrier`: the town crier's scene in Glenborus plays once, not every time the hero comes back.
- `StoryRalphCamera`: when Ralph catches the hero in his private room for the second time, the scene itself gives camera and controls back. Before, only the talk after it did, so in the normal course nothing looks different.
- `StoryMerchantsGuild`: Malcolm lets the hero join the Merchants Guild for 10,000 gold, and takes the gold once.
- `StoryZombieJake`: in the cellar where Zombie Jake holds Elora, the game can be saved between the entrance and the meeting with Jake.
- `StoryJoram`: Joram can no longer be attacked and killed by the hero, like other persons the story needs. It also works in running games.
- `StoryTipsixKey`: the key to the cellar of the Blue Boar Inn exists even if Tipsix is exposed or dead before the hero has heard of the poisoned harvest. In a running game where he is already dead without it, the hero gets it after loading.
- `StoryElrathKey`: the key to Dr. Elrath's house can be found only after the doctor has shown the hero out. Before, it could be used up too early, and the locked house stayed closed. A key the hero already has stays with him.
- `StoryRobBottle`: the ale bottle for Rob's test (Thieves Guild) stays when the hero uses it. Before, it was gone and the test could not be passed.
- `StoryVictor`: Victor and Antoinette are gone after they have said goodbye. Before, one of them came back and stood in Rivertown for good.
- `StoryGarthTrade` (**off by default**, `0`): Garth in the Thieves Guild sells his own goods – gold, many potions and more – instead of a few cheap things. In return he no longer trades with a hero he dislikes: below an attitude of −25 (without the fix −75) his window stays empty and he pays nothing. The new goods come with his next restock.

## Fixed: dead ends in dialogs

Two talks could end in a way that blocked a quest. The mod corrects them while the game reads its dialogs, for new and for running games; no file of the game is changed. Each fix has its own switch in `[Fixes]`: `1` fixed (default), `0` as in the game.

- `DialogMardaneus`: the hero can tell Mardaneus who murdered George, also if he never worked for George.
- `DialogZaknadrix`: the imp Zaknadrix leads on to the magic sphere whatever the hero answers and whenever he ends the talk. A hero who is already stuck there can go on after loading.

## Fixed: crash after many loads

In the game every load leaves files open, and after about a hundred loads in one sitting it crashes. With the mod the hero's animation file, which causes this, is closed after reading.

- `[Fixes] LoadFileLeak`: `1` fixed, `0` as in the game.

## Fixed: crash when saving a game from a patched version

Saves made with the old patches 1.33 and 1.34 load in today's Steam and GOG version, but the game crashes as soon as you save again. With the mod such a game can be saved; weapons and other items keep their names, values and bonuses. Tested with saves of patch 1.33/1.34; those of 1.31 and 1.32 are assumed to be the same.

- `[Fixes] PatchedSaves`: `1` fixed, `0` as in the game.

## Start banner and frame rate

For five seconds after start "Rivellon Renewed v0.02 active" shows in the top-left corner – a quick check that the mod is loaded. Ctrl+Shift+F2 shows or hides the frame rate.

- `[Overlay] Status` (`banner`, `always`, `off`), `[Overlay] BannerSeconds`, `[Overlay] ShowFps`; keys in `[Keys]`.
- The overlay works with the game's Direct3D renderer (the default).

## Logs

`RivellonRenewed.log` in the game folder describes the last start, `RivellonRenewed.prev.log` the one before; older starts are kept in `RivellonRenewed\logs\`. `[General] LogLevel` sets the detail, `[General] LogHistory` how many old logs are kept.
