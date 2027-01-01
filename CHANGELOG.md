# Changelog

## v0.05 – 2027-01-01

Installing, updating and changing settings no longer needs a text editor: v0.05 brings a program that does it all and explains every setting. The movies fill the screen, and Alt+Tab works without flicker, crash or "not responding".

What is new, in detail: [docs/versions/v0.05.md](docs/versions/v0.05.md).

### New: a program for setup and settings

- **`RivellonRenewed.exe` installs, updates and uninstalls the mod and changes its settings**, in English, German and French, by mouse, keyboard or controller. Every setting is explained: how the original is, what the mod does, 15 of them with a pair of pictures. Editing `RivellonRenewed.ini` by hand still works.
- **One file on Windows,** with an icon of its own: start it from the download folder. It finds the game (Steam, GOG) and puts itself into the game folder too. The game is started as before.
- **Steam Deck:** the first installation still uses the zip; after that the program opens from the game's main menu, without leaving Game Mode.
- **Buttons in the main menu:** "Mod settings" at the top left ends the game and opens the program, until you load or begin a game. `MenuButtons=0` switches it off. The banner "Rivellon Renewed" now stays as long as the button and no longer shows at the logo and the intro.
- **New versions are announced** by a second button there. It opens the program, which downloads the new version when you choose it, checks it (SHA-256) and installs it. Your settings stay; the old settings file is kept as `RivellonRenewed.ini.old`. To find new versions the mod asks GitHub at the start; only its name and version are sent. `UpdateCheck=0` switches that off.
- **Your savegames are copied before every installation and update** with the program, to `savegames-backup-v<version>` in the game folder; further copies for the same version end in `-2`, `-3`. `SaveBackup=0` switches that off.

### New: movies, logo and intro

- Movies are as large as the screen allows, undistorted and without a flash of the desktop. This is now on by default; `FullScreenMovies=0` brings the small picture back.
- The English edition shows the Larian logo at the start too, as the others do. If you missed the intro because of that, you see it once. `StartupLogo=0` leaves it as in the original, `never` switches both off.

### Fixed

- Coming back to the game with Alt+Tab, the picture no longer flickers with glimpses of the desktop, and dgVoodoo2's exclusive full screen no longer crashes. After minimizing, the Windows taskbar no longer stays on top of the game (`AltTabFlash`).
- Coming back while the game loads, it is in front again within a few seconds, and Windows no longer says "not responding" (`NotResponding`).
- With the mod the game crashed at the start if the path of its folder had letters that the Windows language does not know, for example Cyrillic ones on a German Windows. That was our fault.

### Updating from v0.04

- **Windows:** download `RivellonRenewed-0.05.exe`, start it and choose **Update**. Your settings stay.
- **Steam Deck:** in Desktop Mode unpack the new zip into the game folder and replace all files. `RivellonRenewed.ini` is replaced by the new one – note your own changes first. The launch options stay. From the next version on the program does this in Game Mode.

### Known issues

- This is the first version that can update itself, so the download from GitHub could only be tried with a server of our own. If it fails, install the next version as above.
- On the Steam Deck the world can look black after you opened the Steam menu with Shift+Tab on a keyboard while the pointer was in a corner of the screen: press Shift once (the game does the same without the mod).
- After the scene in the vampire's cave the bats can kill the hero, who then has almost no health left (the game does the same without the mod): fight them first, or pause right after the scene and drink a healing potion.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- The frame-rate display can appear in a save's preview picture.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe`.
- With dgVoodoo2 the Steam overlay does not show.
- The Russian Steam edition (1.0061) is best effort: the corrected quests and dialogs work, most of the other fixes do nothing there. A Steam Machine is expected to work like the Steam Deck but is not tested.

## v0.04 – 2026-12-31

Quests that broke because you did things in the wrong order, scenes that never ended, skills that never did what they promise, and frost weapons that won every fight: v0.04 corrects about as many faults of the game as v0.03 did.

Each fix has its own switch in `[Fixes]`, and all are on by default. What each one does: [docs/versions/v0.04.md](docs/versions/v0.04.md). All fixed bugs: [docs/fixed-bugs.md](docs/fixed-bugs.md).

**Please note:** the AI assistant tested the fixes one by one in automated runs, partly from prepared saves. No human has played through the whole game with them, so side effects later in the story cannot be ruled out. Corrected story rules are written into your next save and stay there, also without the mod.

### Fights: closer to the original idea

- **Frost weapons are balanced.** We think that freezing with every blow was never intended. Now it takes luck: chance and length grow with the strength of the frost, half of the spirit resistance counts, and a thawed target is safe for a while. So better frost pays off, and bosses hit back now. `FrostWeapons=0` brings the original back. The switch `FrostResistance` of v0.03 is gone.
- **The Scorpion Trap is as strong as it was most likely meant to be.** Its scorpion has the 100 to 500 hit points that the game's data names, instead of 640 to 4200 by a mix-up. `ScorpionTrap=0` brings the strong one back.
- **Thrown spears do the damage their text promises.** It now depends on the spear in your hand: less than before with a simple spear, more with the best ones. `SpearThrow=0` brings the fixed damage back.

### Fixed: quests and scenes

- Eleven more quests no longer break by the order in which things are done, among them Nericon's garden key, Commander Ralph locked in his own room, Homer's trolls, Alix' and Mitox' missions and the bees' garden.
- The statue in the crypt takes the three holy weapons also after a tomb there was opened, in running games too.
- Four scenes no longer take the controls away for good when the person they wait for is dead or somebody else strikes the blow: Boratus' wolves, Elora's rescue, the invitation to the merchants' meeting and Smiruk's axe.
- Closing the talk with Yarun in the assassins' guild or the first one with Penumbra early no longer takes the controls away for good: the close button is locked there.
- Rewards are no longer lost by ending a talk early: Marcus' for the lost caravan, Eleanalessa's or Elean's picture, Gavanariel's bow and Finn's gold can be asked for again, in running games too. At Varlat's ring the close button is locked.
- The dead guard above the prison of Stormfist Castle no longer talks and sends the hero out of the room.
- Rob's bottle and the wine for Corinna stay when the hero uses them, also if they were in a bag before the mod came.

### Fixed: skills and creatures

- True Shot, Crossbow Expertise, the warrior's Lightning Damage, Shield Expertise and the thrown spear do the damage their text promises.
- Banish does its random damage too, Divine Death damages those who resist it, and Embrace Shadows costs less stamina with every step.
- Summoned creatures no longer attack the hero while he is a ghost or in the body of a dead enemy.

### Fixed: windows and crashes

- A new game no longer starts paused with a black world after the load window was opened and closed in the menu.
- The game goes on after saving instead of staying paused until a click; a pause of your own stays.
- The status window shows the right gold at once after the fee of the Merchants Guild.
- The equipment window stays open when a drag that caught nothing is let go over an empty slot.
- The game no longer crashes after a teleport that began with the cursor on a monster.

### GOG, Russian and Korean

- GOG's edition is recognized: no warning about an unknown version in the log.
- Russian texts in the international program (GOG's Russian edition) and the Korean fan translation by AstroAnchovy are readable without changing a setting. With the Korean translation the texts have the original colors.

### Changed

- **Windows:** dgVoodoo2 2.87.8 is part of the zip; the setup no longer downloads anything.
- **Windows:** with display scaling above 100 % the picture stays sharp (`[Display] DpiAware`).
- **A new copy of your savegames:** the first start with v0.04 copies `savegames` once to `savegames-backup-v0.04`, 2 GB at most, the newest saves first. `not-copied.txt` in the copy names saves that were left out. The copy of v0.03 stays as it is. Another limit: `[General] SaveBackupMaxMB`, set before the first start.
- Changes of the mod that belong together take effect together or not at all, and a second game running at the same time keeps its temporary files.

### Updating from v0.03

Unpack the new zip into the game folder and replace all files. `RivellonRenewed.ini` is replaced by the new one – note your own changes first.

- **Windows:** then run `RivellonRenewed-Setup.cmd` and choose **1** again, so that dgVoodoo2 is updated too.
- **Steam Deck:** the launch options stay, there is nothing else to do.

The first start copies your savegames and can take longer.

### Known issues

- After the scene in the vampire's cave the bats can kill the hero, who then has almost no health left (the game does the same without the mod): fight them first, or pause right after the scene and drink a healing potion.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- The frame-rate display (and the start banner in its first seconds) can appear in a save's preview picture.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe`.
- With dgVoodoo2 the Steam overlay does not show.
- The Russian Steam edition (1.0061) is best effort: the corrected quests and dialogs work, most of the other fixes do nothing there. A Steam Machine is expected to work like the Steam Deck but is not tested.

## v0.03 – 2026-12-23

Larian fixed many faults of the game in patches for the CD version, but Steam and GOG sell an edition that lacks many of these fixes. v0.03 brings them back with code of our own, and corrects some faults that no patch ever fixed.

Bug fixes: 36 faults of the game are corrected, each with its own switch in `[Fixes]`. All are on by default. A 37th switch, off by default, lets spirit resistance protect against frost of weapons and traps. What each one does: [docs/versions/v0.03.md](docs/versions/v0.03.md).

**Please note:** the AI assistant tested the fixes one by one in automated runs, partly from prepared saves. No human has played through the whole game with them, so side effects later in the story cannot be ruled out. Corrected story rules are written into your next save and stay there, also without the mod.

### New: a copy of your savegames

- At the first start with v0.03 the mod copies the folder `savegames` once to `savegames-backup-v0.03` in the game folder, before the game runs. This start takes longer when there are many saves, and the copy needs as much disk space as your saves. The mod only reads `savegames` and never changes or deletes the finished copy, also not when it is uninstalled. If the copy fails, a note in the game says so: then copy the folder by hand before you load or save. Switch: `[General] SaveBackup`.

### Fixed: quests and dialogs

- Broken Wheel: Pedro waits until the hero has the clue, instead of attacking and making the quest unsolvable.
- Merchants Guild: Malcolm accepts the 10,000 gold, and takes them once.
- Zaknadrix and Mardaneus: talks that could end in a dead end lead on, for Zaknadrix also in saves that are already stuck; Mardaneus can be told of George's murderer in the council too.
- Trevor hears the report on Tingalf, and pays for it, only after he has asked for proof; a report missing in a save of patch 1.34 comes back.
- Slasher: the scene with Smiruk ends when the hero answers with an attack; before, saving stayed blocked.
- The fight with the trolls at the bridge starts when the hero sees them, not out of sight; the guards no longer call a hero a coward who never saw it.
- Corinna recognises the right wine, Malachias takes a gold piece in every talk, Joram no longer calls Mardaneus sick after the cure, Sir Markham speaks only when the ambush is over.
- In the vampire's cave neither the hero nor the vampire can die before the scene is over.
- Dr. Elrath's key can no longer be used up too early, and Tipsix' key exists even if Tipsix is exposed or dead too soon.
- Rob's bottle stays when the hero uses it; Joram can no longer be killed.
- The game can be saved in Zombie Jake's cellar before the hero has found him.
- The storm ends with the talking tree, the town crier's scene plays once, Victor and Antoinette no longer come back, Ralph's scene gives the controls back itself.
- Finnigan's magic lockpicks no longer vanish for good when the hero lays them on the ground; lost ones show up again.
- Timmy's scene no longer starts up on the hill among the orcs.
- Finnigan sells his own goods and has gold. In return he no longer trades with a hero he clearly dislikes, as in patch 1.34.

### Fixed: crashes and saves

- No crash any more after about a hundred loads in one sitting.
- Games that go back to a save of patch 1.33 or 1.34 can be saved, and no longer crash because of a guard in Verdistis who stood in the middle of a command.
- Skills from worn items no longer change the hero's sight and resistances for good, neither by saving and loading nor by taking the item off. Values that are already wrong in an old save stay.

### Fixed: fights, exploits, movies

- An enemy killed by a blow that also stuns it no longer stays in the death pose without a corpse and loot.
- Closed: items or gold from negative numbers, items doubled in a pause, stacks lost when splitting is cancelled, resurrected enemies that turn hostile and give experience again.
- Optional, off by default (`FrostResistance=1`): spirit resistance protects against frost of weapons and traps, as it does against the spell Freeze – for enemies and for the hero.
- Movies follow the sound options and go on after Alt+Tab.

### Changed

- stb_truetype 1.28 for the bundled fonts (no visible change).

### Updating from v0.02

Windows and Steam Deck: unpack the new zip into the game folder and replace all files. dgVoodoo2 stays at 2.87.6, so the setup need not run again on Windows; the launch options on the Steam Deck stay. `RivellonRenewed.ini` is replaced by the new one – note your own changes first. If you come from v0.01 on Windows, run `RivellonRenewed-Setup.cmd` and choose **1** again. The first start copies your savegames.

### Known issues

- After the scene in the vampire's cave the bats can kill the hero, who then has almost no health left (the game does the same without the mod): fight them first, or pause right after the scene and drink a healing potion.
- After starting a new game the world can stay black with "Game paused" in a corner – click once into the game to continue.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- The frame-rate display (and the start banner in its first seconds) can appear in a save's preview picture.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe`.
- With dgVoodoo2 the Steam overlay does not show.
- The Russian edition (1.0061) is best effort, and some of the fixes do nothing there; a Steam Machine is expected to work like the Steam Deck but is not tested.

## v0.02 – 2026-11-29

The sight package: the hero sees, shoots and lights his way up to the screen's edge, not only to the edge of the 800×600 screen the game was made for – with the balance kept. Windows and Steam Deck.

### New

- The hero sees persons and monsters up to the screen's edge at every resolution; sight bonuses keep their size.
- His bow reaches what he sees, and arrows fly as far as their target. His own arrows aim ahead of a walking target and fly faster with each step of Elven Sight, and Elven Sight's skill text says by how much; enemy archers aim and shoot as in the game.
- Enemies watching him see farther in proportion, so the balance stays; a sneaking Survivor they see as in the game.
- The light circle around him grows with the screen and with each step of Ranger sight (its skill text says so), and no longer goes out at a dungeon's north walls.
- The game's 3D shadows are on at every start, so walls block the light circle; the choice on the performance page is kept.
- A click on a far person makes the hero go up to it before the dialog opens.
- The Wizard swaps places with any person on screen.
- The minimap shows the persons seen on screen, and the black shroud lifts as far as the light circle reaches.
- dgVoodoo2 2.87.6 (the setup updates the files of an earlier setup).

Every feature can be switched off in `RivellonRenewed.ini` (`[Sight]`, `[Features] Shadows`; `[Sight] Combat=original` keeps the original combat reach). Details: [docs/versions/v0.02.md](docs/versions/v0.02.md).

### Updating from v0.01

Windows: unpack the new zip into the game folder and replace all files, then run `RivellonRenewed-Setup.cmd` and choose **1** again (it updates dgVoodoo2). `RivellonRenewed.ini` is replaced by the new one – note your own changes first. Steam Deck: unpack and replace all files; the launch options stay.

### Known issues

- After starting a new game the world can stay black with "Game paused" in a corner – click once into the game to continue.
- If you switch the 3D shadows off on the performance page, the hero's light shines through walls (the game does the same without the mod).
- The frame-rate display (and the start banner in its first seconds) can appear in a save's preview picture.
- If the game crashes in full screen on Windows, turn off the full-screen optimizations for `div.exe`.
- With dgVoodoo2 the Steam overlay does not show.
- The Russian edition (1.0061) is best effort; a Steam Machine is expected to work like the Steam Deck but is not tested.

## v0.01 – 2026-10-31

First release. Its features: [docs/versions/v0.01.md](docs/versions/v0.01.md), their settings: [docs/configuration.md](docs/configuration.md).

## Steps

One line per finished step since the last release, newest first (tests: [docs/test-results.md](docs/test-results.md)). Earlier steps: [v0.05](docs/archive/changelog-v0.05.md), [v0.04](docs/archive/changelog-v0.04.md), [v0.03](docs/archive/changelog-v0.03.md), [v0.02](docs/archive/changelog-v0.02.md), [v0.01](docs/archive/changelog-2026-10.md).

| Date | Step |
|---|---|
| 2027-01-01 | Docs: steps and test results of v0.05 moved to the archive |
