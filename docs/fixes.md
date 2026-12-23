# Fixed bugs of the game

Which bugs of Divine Divinity the mod corrects, and the switches in `[Fixes]` of `RivellonRenewed.ini`. All but `StoryVampire` are on by default. Causes and tests: [re/README.md](re/README.md). Other features: [features.md](features.md).

**How well tested:** each fix was tried in the game on its own, on Windows and most of them on the Steam Deck, often from prepared saves and with scenes reached by a test tool. Nobody has played through the whole game with all of them yet, so side effects much later in the story cannot be ruled out. Keep a copy of the folder `savegames`. Corrected story rules are written into the next save and stay there, also with the switch at 0 or without the mod.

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

The game's quests run on story rules, and a few of them are faulty. The mod corrects these rules while the game loads a story – for a new game and for a running one; no file of the game and no save is changed by that. Larian corrected these rules, all but those of Tipsix' key and the last five of the list, in patch 1.34, which the Steam and GOG versions do not have. Each fix has its own switch in `[Fixes]` of `RivellonRenewed.ini`: `1` fixed (default), `0` as in the game. A game saved with a corrected rule keeps it, also without the mod.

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
- `StoryGarthTrade`: Garth in the Thieves Guild sells his own goods – gold, many potions and more – instead of a few cheap things. In return he no longer trades with a hero he dislikes: below an attitude of −25 (without the fix −75) his window stays empty and he pays nothing. The new goods come with his next restock.
- `StorySlasher`: the scene with Smiruk and his axe Slasher ends when the hero's answer makes the orcs attack. Before, it never ended, and the game could not be saved any more.
- `StoryCorinnaWine`: Corinna likes the right wine. Before, she always called it a bad one, because she had already taken it from the hero when she tasted it.
- `StoryMarkham`: Sir Markham speaks to the hero only when the scene of the troll ambush is over.
- `StoryBridgeTrolls`: the fight between guards and trolls at the bridge starts when the hero sees one of the trolls. Before, it started as soon as he came near, was over before he arrived, and the guards called him a coward. A hero who watches and does not help still is one.
- `StoryVampire` (**off by default**): in the scene in the vampire's cave neither the hero nor the vampire can die before the last text is closed. Off, because in the German game small creatures of the cave often bit the hero right after the scene, when he has 3 hit points left; the cause is not known.

## Fixed: dead ends and wrong answers in dialogs

Some talks could end in a way that blocked a quest, or offered the wrong answers. The mod corrects them while the game reads its dialogs, for new and for running games; no file of the game is changed. Each fix has its own switch in `[Fixes]`: `1` fixed (default), `0` as in the game.

- `DialogMardaneus`: the hero can tell Mardaneus who murdered George, also if he never worked for George, and also in the Council of Seven.
- `DialogZaknadrix`: the imp Zaknadrix leads on to the magic sphere whatever the hero answers and whenever he ends the talk. A hero who is already stuck there can go on after loading.
- `DialogTrevor`: the hero can report Tingalf to Trevor only after Trevor, in the Merchants Guild, has asked for proof. Before, a hero who did not belong to the guild could do it and got the 1000 gold. In saves of patch 1.34, where the report can be missing, it comes back.
- `DialogMalachias`: Malachias takes a gold piece in every talk, not only in the first.
- `DialogJoram`: Joram no longer speaks of Mardaneus being sick after the cure.

## Fixed: crash after many loads

In the game every load leaves files open, and after about a hundred loads in one sitting it crashes. With the mod the hero's animation file, which causes this, is closed after reading.

- `[Fixes] LoadFileLeak`: `1` fixed, `0` as in the game.

## Fixed: crash when saving a game from a patched version

Saves made with the old patches 1.33 and 1.34 load in today's Steam and GOG version, but the game crashes as soon as you save again. With the mod such a game can be saved; weapons and other items keep their names, values and bonuses. Tested with saves of patch 1.33/1.34; those of 1.31 and 1.32 are assumed to be the same.

- `[Fixes] PatchedSaves`: `1` fixed, `0` as in the game.

## Fixed: crash after loading a game from patch 1.34

Saves made with patch 1.34 after the first visit to Verdistis can hold a town guard who stands in the middle of a movement command. After loading, the game then reads memory that has nothing to do with him and may crash, now or in the next load. With the mod he is set right on loading, and the next save keeps him right. The Russian version is left as it is.

- `[Fixes] VerdistisPatrol`: `1` fixed, `0` as in the game.
