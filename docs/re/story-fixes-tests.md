# Tests of the story fixes in the game

What was tried in the game for each story fix, with its key at 0 (as in the game) and 1 (fixed), and what was forced. Causes and changes: [story-fixes.md](story-fixes.md); dialogs: [dialogs.md](dialogs.md).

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

The last five on Windows (T1.85-W): English game with key 0 and 1, German game with key 1, each also with save and load. The hero was set to the places by the probe:

- **Slasher:** 0 = `SceneIsRunning 0` never comes, saving stays blocked; 1 = the scene ends after an attack, a mocking or a polite answer, saving works, a later scene starts and ends. Forced: the axe, the hero immortal.
- **Corinna's wine:** 0 = "Yeuch!"; 1 = she likes it, and the ritual runs to its success. Forced: one missing plant.
- **Sir Markham:** 0 = with the trolls killed at once the talk opens from 0.2 s before to 0.6 s after the end of the scene (1 of 3 inside it), a small fault; 1 = always after it (three runs English, two German). Forced: the trolls' death.
- **Trolls at the bridge:** 0 = at the edge the fight starts and the trolls are dead after 15 and 31 s, then "coward"; 1 = nothing at the edge for 60 s, about 80 px further `NpcSees` comes and the fight starts with the trolls in the picture; it also starts from the east and north, on entering the region. Helped = thanks, walked away = coward. Both languages the same.
- **Vampire's cave:** the marks are right on every way tried (normal, poisoned, save and load, refusal), and with key 0 a poisoned hero dies in the gap of 5 to 7 s. A vampire killed in the middle of the scene by the probe leaves the scene open; nobody stays immortal. Bats of the cave bit the hero (3 of 349 hit points) after the scene in 5 of 5 runs with key 1 and 0 of 5 without the protection to the end (German game); the Deck did not repeat this difference (below).

The last five and the dialogs of Trevor, Malachias, Joram and Mardaneus in the council on the Steam Deck (T1.86-D, German game, key 1, each with save and load; the hero was set to the places by the probe):

- **As on Windows:** Slasher (mocking answer), Corinna (she likes the wine; the ritual not played), Malachias (gold three times), Joram, the council, Trevor (report back in a save of patch 1.34, 1000 gold once).
- **Sir Markham:** talk 1.56 s and 0.07 s after the end of the scene; once his timer ran out 0.15 s before the end, and the talk waited.
- **Trolls at the bridge:** 62 s inside the west edge nothing, about 60 px further the fight starts with one troll in the picture (1280×800). The end of the fight was not played.
- **Vampire's cave (T1.88-D):** bats attacked after the scene in 3 of 4 runs with key 0 and 1 of 3 with key 1, too few to show a difference; never during the scene. Paused 0.4 s after the scene and healed with a potion during the pause, the hero survived in 6 of 6 runs (2 with key 0, 4 with key 1); without both he died in 2 of 2 (one each). With the seven bats killed first (by the probe) nobody attacked in 2 runs, and no new ones came. On foot the hero passes the bats before the scene starts.
