# Story files and the story fixes

The quests run on rules of Larian's story engine Osiris (`OsirisDLL.dll`). All rules, facts and goals stand in one file, `story.000`. Versions of the story and what a load does with older saves: [patch-134.md](patch-134.md). The mod's code: `src/game/story.*` (reader), `src/features/storyfixes.*` (fixes).

How the game loads and saves the file, and its format: [story-files.md](story-files.md).

## The mod's way

1. `COsiris::Load` is hooked by its exported name. Both files of a merge, new games and saves pass it.
2. The file is read and parsed completely. Every fix looks for its rule by goal name, conditions and actions, never by number, and compares all it relies on. Result per fix: needed, right already (patch 1.34 or a save of this mod), or not as expected – then this fix does nothing and the log has a warning.
3. Only the bytes of the faulty parts are replaced; all others stay. The result is parsed again and every fix must be found in it, otherwise nothing is used.
4. The game loads the result from a temporary copy (`%TEMP%`, else the mod's folder `RivellonRenewed\`; `RivellonRenewed-story-<process>.tmp`), which is deleted right after; copies left by a crash go at the next start. If no copy can be written or `Load` refuses it, the game loads its own file. Game files and saves are never written.

Reading, correcting and checking a 4 MB story takes 11–19 ms, the load itself about 200 ms (dev PC).

## The eighteen faults

The eighteenth, `StoryFinnigan`, has its own file: [finnigan.md](finnigan.md). Quests blocked by the order of actions, such as `StoryHolyWeapons`: [quest-order.md](quest-order.md).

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
| `StoryVampire` | `Vampire_Cave` | after the sacrifice the hero has 1 % health, and he and the vampire lose their immortality at the first timer, long before scene 97 is over; the vampire's death would end the goal with the scene open | both calls move to the end of the last monologue, where the scene ends, and stand in the goal's EXIT too, so nobody can keep the immortality |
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
- **A key is used up:** opening a lock with a key takes the key from the inventory (`0x588B00`, `0x507800`); seen in the game (T1.110-W).
- **Dr. Elrath's rules start only once:** the end of scene 72 completes the goal `Elrath`, so its new rule never hides the key again.
- **Object property 9** (`SetObjectBitProperty`) makes an object vanish when it is used: `0x588B00`, through which every use goes, returns nothing for it, and `0x4B18F0` then takes the item out of the bag.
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

Tests in the game: [story-fixes-tests.md](story-fixes-tests.md).

## Items kept when used

Rob's bottle (`OBJECT_rob_test2_bottle`) and Anthrabert's wine (`OBJECT_Z_Summoner_Wine`) in a bag are out of reach of the story rules (see [Limits](#limits)). So the property is also taken away at the use (`src/features/objectuse.*`):

- **Where:** at the start of `0x588B00`. Property 9 has no value (size 0 in the table at `0x655A98`), so only bit 9 of the object's flags goes. The game then returns the object, and `0x4B18F0` writes its flags back into the bag: the next save has it right.
- **Which:** only an object with the number of one of the two names, read from the game's `story.000`, and with properties 7, 8, 13, 16 and 18, which both have on the ground and in every save looked at; otherwise nothing is changed and the log has one warning. The class number does not serve: it differs between ground and bag (bottle 4229 and 3040, wine 2981 and 3001).
- **Keys:** each item with its own, `StoryRobBottle` and `StoryWineMerchant`. The hook is shared with [`GardenKey`](quest-order.md#the-key-to-nericons-garden-gardenkey) and set once if one of the three is on.
- **Log:** a line at the start says what is watched for; a second one comes only when an item is really corrected.
- **Not covered:** the Russian Steam edition (1.0061), where the code is not found: there only the story rules act.
- In the game: T1.158-D to T1.160-D (German); the wine also in T1.164-W (English).

## Limits

- What has already gone wrong in a running game stays: Pedro attacked or dead, a storm of a dead talking tree. The exception is the key: a dead Tipsix without it is made good.
- A completed goal switches off all its rules: after the town crier's scene, the rule that removes the crier and his listeners once the axe of stone is back no longer runs. 1.34 behaves the same.
- A save keeps the rules it was saved with. Setting a key to 0 later does not bring the fault back there.
- A key to Dr. Elrath's door that was used up before the mod came does not come back.
- **Object functions reach only what lies on the hero's map:** `0x515CF0`, which runs them all (`SetObjectBitProperty`, `SetObjectVisibility`, locks), looks the object up among the placed ones of the current map (`0x585D10`) and otherwise only writes a line into the game's log. So the rules do not reach Rob's bottle in a bag (T1.153-D; that is done [at the use](#items-kept-when-used)), and `StoryElrathKey` hides the key only if the save is loaded on the main map. `PutObjectInInventory` uses the same search.
- A bottle already drunk does not come back, and a Victor or Antoinette already standing in Rivertown stays there (the goal is over).
- Garth keeps the goods he has until his next restock.
- Corinna's wine helps only if her tasting talk is still ahead.
- Not covered: faults in dialogs ([dialogs.md](dialogs.md)) and regions ([regions.md](regions.md)), and rules that have already run at the start of a game.
