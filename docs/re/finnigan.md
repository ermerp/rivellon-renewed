# Finnigan's lockpicks and his shop

Finnigan, called Garth (Thieves Guild, Verdistis), wants his magic lockpicks back from the desk of commander Kratus. The mod's fix: `[Fixes] StoryFinnigan`, a story rule like those in [story-fixes.md](story-fixes.md).

## The lockpicks

- **Fault:** the scene that prepares Verdistis (goal `INIT Verdistis`) marks the lockpicks as invisible and then puts them into the desk. When the hero takes the job, the goal `Finnigan` wants to show them again, but the call `SetObjectVisibility` finds a named object only while it **lies on the map** (`0x585D10`, map `[0x658BDC]`), not inside a desk or a bag. So the mark stays. In desk and bag the picks are drawn all the same; **once they lie on the ground they are invisible, without a tooltip and out of reach of the mouse**, for good, and the quest cannot be finished. 1.34 never hides them and puts them into the desk when the job is taken.
- **Change:** three rules in the goal `AAA_FirstGoal`, which never ends: the picks are shown when they are dropped, and on `StoryStarts` and `MapChanged` once the job is taken – for those who have lost them already. None of them acts after the reward: there the story takes the picks away and hides them on purpose.
- **No fault:** the picks give +20 dexterity while the hero carries them, and take exactly 20 back. The reward (lockpicks, one potion of stamina, experience) comes in 1.0062A too; 1.34 gives a second potion, which is an extra and not taken over.

## The shop

Players report that finishing the quest takes away his lockpicks and goods. **The quest does not touch the shop:** the goods are the same before and after the reward. They are poor in every restock, also before the quest, because of the second list of goods; `StoryGarthTrade` ([story-fixes.md](story-fixes.md)) corrects that. Seen: 31 gold and nothing else without that fix, 483 gold and goods worth 30,977 with it. A restock after the reward was not waited for.

## Tested (T1.88-W; key 1 also T1.89-D)

- Key 0: dropped picks are gone from sight, clicks find nothing, also after save and load. Key 1: they lie there with their tooltip, also after save and load; the save made with key 0 is repaired on loading, the picks can be picked up and handed over, the reward comes, and they stay hidden afterwards, also after save and load.
- The story of 1.34 is recognized as right and left alone (unit test and check of the file).
- Forced by the test tool: the places, the start of the talk, Kratus sent out of his room. The picks were moved with the mouse.
- Not tested: a game begun with 1.34 before the job was taken. There the picks may never have been put into the desk.
