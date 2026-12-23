# Story files and the story fixes

The quests run on rules of Larian's story engine Osiris (`OsirisDLL.dll`). All rules, facts and goals stand in one file, `story.000`. Versions of the story and what a load does with older saves: [patch-134.md](patch-134.md). The mod's code: `src/game/story.*` (reader), `src/features/storyfixes.*` (fixes).

How the game loads and saves the file, and its format: [story-files.md](story-files.md).

## The mod's way

1. `COsiris::Load` is hooked by its exported name. Both files of a merge, new games and saves pass it.
2. The file is read and parsed completely. Every fix looks for its rule by goal name, conditions and actions, never by number, and compares all it relies on. Result per fix: needed, right already (patch 1.34 or a save of this mod), or not as expected – then this fix does nothing and the log has a warning.
3. Only the bytes of the faulty parts are replaced; all others stay. The result is parsed again and every fix must be found in it, otherwise nothing is used.
4. The game loads the result from a temporary copy (`%TEMP%`, else the mod's folder `RivellonRenewed\`; `RivellonRenewed-story-<process>.tmp`), which is deleted right after; copies left by a crash go at the next start. If no copy can be written or `Load` refuses it, the game loads its own file. Game files and saves are never written.

Reading, correcting and checking a 4 MB story takes 11–19 ms, the load itself about 200 ms (dev PC).

## The seventeen faults

Compared with patch 1.34, whose rules the fixes follow. Tipsix' key and the last five are faults in 1.34 too; those five changes are our own.

| Key in `[Fixes]` | Goal | Fault | Change |
|---|---|---|---|
| `StoryBrokenWheel` | `Pedro_Sewers` | Pedro's scene starts with `caravan_player_knows_fate_of_caravan_members`, his dialog needs `caravan_has_clue2` | the scene waits for `caravan_has_clue2` |
| `StoryWeather` | `Talking Tree` | the weather stops only when the hero leaves the region; the tree's death completes the goal while he is inside | `StopStoryWeather` when the goal ends |
| `StoryTownCrier` | `Dwarven_Towncrier` | the goal stays open after scene 95, leaving Glenborus starts it again after a while | the scene completes the goal |
| `StoryRalphCamera` | `Ralph` | scene 135 ends without `ShiftToNpc(NPC_Hero)`, which gives back camera, interface and movement | the call is added |
| `StoryMerchantsGuild` | `Malcolm`, `Merchants_Guild` | the gold is checked on `PreStartDialog` with one value, the game raises it with two; the fee is taken at every talk with Malcolm as a member while Maria lives | a rule for the form with two values; the fee only while the mark "paid" (name as in 1.34) is not set – one new condition, one new rule, three adaptors at the end of their lists |
| `StoryZombieJake` | `Zombie Jake Poor Graveyard Cellar` | scene 54 starts at the entrance of the cellar and stays open after its first monologue, until the hero has found Jake and the second one is over | the scene ends after the first part and starts again for the second, as in 1.34: one condition, one rule, two actions |
| `StoryJoram` | `Story Npcs` (new rule) | Joram is no story person, so the hero can attack and kill him | on `StoryStarts`: made a story person, unless he is one, is dead or the story has made him an enemy (`NoReputationEffects`). 1.34 does it in the goal's INIT, which running games have behind them |
| `StoryTipsixKey` | `AAA_FirstGoal` (three new rules; it never ends) | Tipsix gets the key to the cellar of the Blue Boar Inn only when the hero hears of the poisoned harvest, and only while the goal `Tipsix` is open; being exposed or dead closes it | the key was never in anybody's hands (no `ObjectState` for it) and Tipsix is exposed: he gets it; he dies: the hero gets it; he is dead already: the hero gets it on `StoryStarts` |
| `StoryElrathKey` | `Elrath` (new rule, one action) | the key to Dr. Elrath's front door lies in the open from the start. A hero who uses it before the doctor has shown him out loses it: a key goes into the lock, and scene 72 then locks the door with `Lock_Direct` | on `StoryStarts` the key is hidden, unless the hero has or had it (`ObjectState`); the end of scene 72 shows it. 1.34 hides it in a rule of `INIT Main Map` instead, which running games have behind them |
| `StoryRobBottle` | `AAA_FirstGoal` (two new rules) | the ale bottle for Rob's second test is an ordinary drink: used once, it is gone, and the test cannot be passed | its property "disappears when used" is taken away on `StoryStarts` and on arrival in Verdistis (map 1). 1.34 does it in the INIT of `INIT Verdistis`, which running games have behind them |
| `StoryVictor` | `Victor` | Victor and Antoinette walk away together; a timer sets both aside after 4.7 s, but the slower one is still walking (26 s) | as in 1.34: the timer only ends the scene, each person goes when the own walk has ended, and both walks and the scene together complete the goal |
| `StoryGarthTrade` | `AAA_FirstGoal` (two new rules) | `Npc Traders` gives Garth, set up in `Finnigan` already, a second list of goods (`npc_trader`) and the lowest attitude −99 (−75 once the story has gone through all persons) instead of −25 | on `StoryStarts`, only while both values are still those: the second list goes, the limit is −25 again. 1.34 has no such entries in `Npc Traders` |
| `StorySlasher` | `Slasher` | a wrong axe for Smiruk, answered with an attack: the rule that should end scene 50 asks `SceneRunning(50)`, but only 1 ever stands there, and the goal ends at the same moment | the rule asks for 1; `EndScene(50)` does nothing unless scene 50 is the one that runs |
| `StoryCorinnaWine` | `Corinna` | Corinna takes the wine at the end of one talk and tastes it in the next; before every talk the mark "hero has the right wine" is cleared if the wine is not in his inventory, so she always tastes a bad one | the clearing rule gets one condition more: not once she has been given the wine (`Triggered("summoner gets true wine")`) |
| `StoryVampire` (off by default) | `Vampire_Cave` | after the sacrifice the hero has 1 % health, and he and the vampire lose their immortality at the first timer, long before scene 97 is over; the vampire's death would end the goal with the scene open | both calls move to the end of the last monologue, where the scene ends, and stand in the goal's EXIT too, so nobody can keep the immortality |
| `StoryMarkham` | `Ambush_Paladin` | Sir Markham speaks 100 ticks after the last troll's death, also while the opening scene 94 still runs; its end then disturbs the talk | the talk also needs "scene 94 is not open"; a new rule starts the timer again (50 ticks) while it is. `Talking Tree` and `Wastelands Swamp` repeat timers the same way |
| `StoryBridgeTrolls` | `Bridge Guard` | the hero's first step into the region `bridge_troll_hatch`, 600 to 800 px away at the west edge, starts the fight; the immortal guards win alone, and "helped" needs a hit by the hero | the rule also asks for `Sees(NPC_Hero, troll 1)`; two new rules (one per troll) start the fight on `Sees` and `InRegion` |

What the engine does with these (read in the code of 1.0062A):

- **An open scene blocks saving:** the call `SceneIsRunning` sets the player object's (`[0x658C04]`) `+0x4EC` (`0x4A6C30`; 0 = a scene runs, 1 = none), which the test "may be saved" (`0x4A6E90`) returns. After more than 15 minutes (900,001 ms) the game reports a scene that did not end (`0x4A6C60`). The second part of scene 54 must stay a scene: a game saved in the middle of its monologue would lose the event that lets Jake attack.
- **Scenes in the story:** `SceneRunning(1)` = some scene runs, `SceneStarted(n)` = scene n does. A scene started meanwhile waits until the open one ends, so one that never ends holds back all later ones.
- **Immortal** (`SetImmortal`, `0x513850`; also the script commands "cannot die"/"can die", `0x4329A0`): bit `0x10000` in the agent's flags `+0x224`. The damage functions test it (`0x417550`, `0x417B40`, `0x418550`, `0x4DCFD0`); a deadly hit in `0x417550` leaves 1 hit point.
- **Story person** (`StoryNpc`, `0x42D210`): bit `0x10` in the agent's flags `+0x220`; the attack (`0x417050`) and the choice of a target (`0x41E4E0`) refuse such agents. The flag is saved with the agent. A talk sets the same bit while it lasts; for a story person it stays afterwards. A click on a story person in combat mode puts the weapon away and opens the ordinary talk, on others a talk with the answer "attack". In the Steam start data Joram has neither the flag nor the fact `IsStoryNpc`, in 1.34 both.
- **Tipsix is invisible** (`+0x224` bit `0x100`) from the start until the hero hears of the harvest, and `NpcSees` leaves invisible agents out (`0x4356F0`). So the hero does not meet him early in the normal course; what could still hit him (spells with an area?) is not known. Whether this fault is behind players' reports of a missing key is open.
- **A death reaches the story only with a killer:** `NpcKilled` and `NpcKilledBy` are raised together by `0x510100` (victim, killer); for a blow the damage function does it (`0x417F55`) before it calls the die method. The die method alone raises neither, so the fact `Dead` stays away.
- **No fault: the Demon of Lies killed by a summoned creature.** The rule that ends the game (goal `FD Demon Of Lies`) wants the hero as the killer, 1.34 has a rule of its own for it. But `0x510100` treats agent 220, the demon, specially: with another killer than the hero it raises both events a second time with the hero as the killer (the Russian EXE 1.0061 too, 1.34 not). A changed rule could not help a creature anyway: the story engine refuses persons without a name in the story (`COsiris::Event` returns false). Tried in the game: the last blow by a creature the hero had revived, end movie and end of the game follow; with the hero dead they do not.
- `PutObjectInInventory` moves the one existing object, it makes no second one. The game itself calls it again for every quest object the hero picks up.
- **A key is used up:** opening a lock with a key takes the key from the inventory (`0x588B00`, `0x507800`); read in the code, not seen in the game.
- **Dr. Elrath's rules start only once:** the end of scene 72 completes the goal `Elrath`, so its new rule never hides the key again.
- **Object property 9** (`SetObjectBitProperty`) makes an object vanish when it is used.
- **A walk outlives being set aside:** a person moved to the place for removed persons in the middle of a scripted walk goes on walking, returns to the world and stands at the walk's end for good. In a loaded save the walk ends right after the load.
- **Two lists of goods for one trader:** at a restock the story calls `GenerateItems` once for each list, and each call replaces what the one before made. So Garth only ever had the few cheap things of the second list. New goods are made when the trade opens and the interval has passed (5 hours for his own list, 48 for the common one).
- **Below the lowest attitude** a trader's window still opens, but it is empty, and he pays nothing (price factors 3 and 0).

## Checked without the game

A small 32-bit program (not in the repo) loads stories with the game's own `OsirisDLL.dll`, stands in for the functions of `div.exe` and sends events:

- `Load` accepts the corrected installed story and the corrected test save; `Save` writes back the same nodes, wires, adaptors, facts and goals. Loaded without the mod, such a save works and stays as it is.
- Comparison with a reader of its own in Python: only the rules above differ, the same in the installed story and the test save. The goal of Zombie Jake's cellar has the same rules as in 1.34. The story of 1.34 and 51 saves of a game patched to 1.34 are recognised as right already, except for the key.
- Each fault appears with the original story and is gone with the corrected one, in saves taken through the merge; for the guild also in a new game and after save and load.
- The cellar: with the original story the scene runs from the entrance to the end of the second monologue, with the corrected one it ends after the first and starts again at Jake, also with save and load in between.
- Joram: one call after the first load, none after the next, none for a dead, hostile or already protected Joram (saves from 1.34 bring the fact with them through the merge).
- The key: handed out once in each order (exposed first, killed first, already dead in a save), not again when it is looted, dropped, picked up or the game is loaded; in the normal order, and in five merged saves from 1.34 (before and after the key), the mod's rules do nothing.
- Dr. Elrath's key: hidden on the first load, shown when scene 72 ends, not hidden again afterwards; not hidden if the hero has it already, also after save and load.
- Rob's bottle: the property is taken away on load and on arrival, also after save and load. Victor: the goal completes for every order of the three events, also with a save in between. Garth: both starting values (new game −99, running game −75) become −25, stable after save and load. In the 51 saves from 1.34 all three are recognised as right already.
- Slasher, Corinna, vampire, Markham: 69 stories (German, English, French, Russian, 1.34, 17 test saves, 51 saves of a patched game) are corrected; only the rules named above differ, in four goals. Each fault appears before and is gone after, in a new game, in running saves (005, 028, 019 of the 51), after save and load and through the merge.
  - Slasher: a later scene starts, also one already waiting; the same calls as before with the polite answer, with an attack outside the scene and in another scene.
  - Corinna: with only a wrong wine, or the right one dropped before the talk, everything is as before.
  - Vampire: killed in spite of all at each of eight points of the scene, both are mortal at the end; the refusal is as before.
  - Markham: the normal course and a hero who has left the region are as before.
- The trolls at the bridge: 74 stories are corrected, only `Bridge Guard` differs. At the edge without sight nothing happens; seen inside the region, or seen from outside and then entered, the fight starts, once only, also after save and load.

## Tested in the game

The first five on Windows (T1.78-W), in the English game each with its key at 0 and at 1 from the same untouched save, in the German game with 1 and the same result:

- **`StoryBrokenWheel`:** 0 = Pedro's scene without the answer about the caravan, then his attack; 1 = neither scene nor attack without the clue, and in a later save with the clue the scene with that answer. Forced: the way there (teleport).
- **`StoryWeather`:** 0 = no `StopStoryWeather` after the tree's death, the rain goes on, also after leaving and returning; 1 = the call comes, the rain stops. Forced: tea and poison barrel, teleport; the barrel was dragged onto the tree with the mouse.
- **`StoryTownCrier`:** 0 = leaving Glenborus starts a timer of 5000 ticks (167 s), after it the scene plays again on the return; 1 = no timer, no second scene after 180 s. Forced: teleports.
- **`StoryMerchantsGuild`:** 0 = no answer to pay, with 138,945 gold; 1 = paid once, member, nothing taken in two more talks. Forced: Malcolm set beside his chair, which covers him to the mouse. The fee taken at every talk was not seen in the game: with 0 there was no way to pay in the first place.
- **`StoryRalphCamera`:** 1 = `InterfaceDisabled` 0 comes at the end of scene 135, the guard arrests the hero, who can walk in the cell. **0 = the call is missing, but nothing is broken:** Ralph's talk starts 0.01 s later and its end gives everything back. By the rules the talk is left out only if Ralph cannot call guards; no normal situation for that was found. Forced: teleport to the door and its lock.

The next three fixes on the Steam Deck (T1.79-D) and on Windows (T1.78-W German, T1.81-W English game) with the same results, each with its key at 0 and at 1 from the same save:

- **By the game itself:** the first monologue in the cellar and with key 0 the blocked saving (menu entry grey, no quicksave, also outside the cellar); with key 1 saving after it, after loading that save the second part (saving blocked for its 16 seconds only), then Jake's attack. Joram: with key 0 hit by the hero, with key 1 protected right after loading, after a talk and after save and load; the fact `IsStoryNpc(NPC_Joram)`, which only the new rule can set, shows that `StoryStarts` reaches it. The key: once in the inventory, and the story notes by itself that the hero carries it.
- **Forced:** the fact "hero has entered the cellar" was taken out of one save and `Dead(NPC_Tipsix)` put into another. The living Tipsix was killed from afar by the probe (kill events and die method, as the damage function calls them). The other undead on the way to Jake were removed the same way; on Windows the hero was moved to Jake instead.
- **Dr. Elrath's key (T1.80-D on the Steam Deck, T1.81-W on Windows in both languages):** with key 0 it lies by the wall before the doctor was ever visited and can be picked up; with key 1 it is not there, also after save and load, and lies there once the scene has run; it stays there and in the inventory over save and load. Forced: the hero was set beside the key and into the house, and the event "door opened" was sent. Dialogs, scene and lock ran by themselves. A click on the locked door from inside opens it and uses the key up; from outside the roof covers the door for the mouse at the spot tried.

The last three on the Steam Deck (T1.82-D) and on Windows (T1.83-W: English game with key 0 and 1, German game with key 1) with the same results, each key value from the same save; numbers from the Deck unless named:

- **Rob's bottle:** with key 0 a double click in the inventory uses it up; with key 1 it stays after two, also in a save made with key 0 and after save and load. Forced: the hero's place and the event that gives the mission.
- **Victor and Antoinette:** with key 0 Victor stands before the inn in Rivertown again after 26 s; with key 1 each goes at the end of the own walk (twice; who is slower differs, and on Windows both were once slower than the scene's timer: 38 s and 56 s), also when saved in the middle and loaded. Forced: the hero's place and the event "Victor leaves".
- **Garth:** the same save (`T-Licht-Mauer`), restocked by the game when the trade opened: with key 0 four cheap things worth 36 and no gold, with key 1 190 gold, potions and more, worth 29,330, the same after save and load (Windows: three things worth 3; 367 and 413 gold, worth 39,051 and 38,907). At attitude −50 (lowered by the probe through the game's own event): with key 0 he trades at 2.6 / 0.6 times the value, with key 1 the window is empty. Forced: the hero's place.
- **Not tried in the game:** Tipsix exposed before the hero has heard of the harvest. Garth in a new game. The bottle handed to Rob.

The last five on Windows: English game with key 0 and 1, German game with key 1, each also with save and load. The hero was set to the places by the probe:

- **Slasher:** 0 = `SceneIsRunning 0` never comes, saving stays blocked; 1 = the scene ends after an attack, a mocking or a polite answer, saving works, a later scene starts and ends. Forced: the axe, the hero immortal.
- **Corinna's wine:** 0 = "Yeuch!"; 1 = she likes it, and the ritual runs to its success. Forced: one missing plant.
- **Sir Markham:** 0 = with the trolls killed at once the talk opens from 0.2 s before to 0.6 s after the end of the scene (1 of 3 inside it), a small fault; 1 = always after it (three runs English, two German). Forced: the trolls' death.
- **Trolls at the bridge:** 0 = at the edge the fight starts and the trolls are dead after 15 and 31 s, then "coward"; 1 = nothing at the edge for 60 s, about 80 px further `NpcSees` comes and the fight starts with the trolls in the picture; it also starts from the east and north, on entering the region. Helped = thanks, walked away = coward. Both languages the same.
- **Vampire's cave, why it is off:** the marks are right on every way tried (normal, poisoned, save and load, refusal), and with key 0 a poisoned hero dies in the gap of 5 to 7 s. But in the German game small creatures of the cave bit the hero, who has 3 of 349 hit points then, in 5 of 5 runs with the fix, and he died in 2 of them right after the scene and once more right after loading; as in the original it was 0 of 5. The cause in the engine was not found. Bites were not counted in the English game. A vampire killed in the middle of the scene by the probe leaves the scene open; nobody stays immortal.

## Limits

- What has already gone wrong in a running game stays: Pedro attacked or dead, a storm of a dead talking tree. The exception is the key: a dead Tipsix without it is made good.
- A completed goal switches off all its rules: after the town crier's scene, the rule that removes the crier and his listeners once the axe of stone is back no longer runs. 1.34 behaves the same.
- A save keeps the rules it was saved with. Setting a key to 0 later does not bring the fault back there.
- A key to Dr. Elrath's door that was used up before the mod came does not come back.
- A bottle already drunk does not come back, and a Victor or Antoinette already standing in Rivertown stays there (the goal is over).
- Garth keeps the goods he has until his next restock.
- Corinna's wine helps only if her tasting talk is still ahead.
- Not covered: faults in dialogs ([dialogs.md](dialogs.md)) and regions (other files), and rules that have already run at the start of a game.
