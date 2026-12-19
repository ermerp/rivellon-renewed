# Engine bugs: causes in 1.0062A

Static reading (Ghidra 12.2) of known bugs, with Larian's patch EXE 1.0034A (`patch-134.md`) as the comparison: what 1.34 does differently at the same place is a fix 1.0062A lacks. **Only the first bug is tested in the game (T1.68-W, T1.69-W, T1.69-D), the rest is not.** Leads: OpenDivine `re_docs/stats.md`, `skills-magic.md`, `combat.md` (stats object, spell records, effect ids). Addresses are 1.0062A unless marked 1.34.

## Skills from items raise the base stats on every save and load (confirmed in game)

- **Which skills:** Elven Sight (`IncreasedRange`), Ranger sight and Antimagic (`AntimagicBoost`, 5 points at each step) write their bonus into the hero's **base** stats (stats object: sight `+0x54`, resistances `+0x5C`–`+0x68`) when learned or raised, and the base stats are saved as they are.
- **Cause:** near the end of loading (`0x502BF0`, call at `0x503842`) `0x422BC0` puts every worn item on again through `0x41DD70`. The recompute `0x55B9B0` then grants the item's skills again (`0x544140`) and the learn/raise method adds the bonus to a base that already contains it. Taking the item off subtracts it once.
- **Where an item keeps its skills:** in its type, not in the item (`CItem+0x84` → `CItemStatistic`): a list of records (begin `+0x24`, end `+0x28`), skill id first in each. Worn items: stats object `+0xF0`, 11 slots, flags at `+0xC4` (1 = skills not applied: set when an item is put on or becomes unusable, cleared when the recompute grants the skills). Generated types (`+0x168` set) are saved with the game, the others are not. `0x544140` finds the skill by its id (`+0x2C` of the skill object).
- **Effect (T1.68-W):** each save followed by a load adds +1 base sight (Ranger sight) and +5 to all four base resistances (Antimagic), permanently; the skill level stays the same. Loading the same save again without saving adds nothing more.
- **Why only the base is wrong after a load (read in the code):** every skill keeps its own learned points (`+0x4C`) apart from its value (`+0x20`). The skill loader `0x541560` sets the value back to the own points, so the item's share is gone before the items are put on again; the stats loader `0x559E60` has no such step for the base stats.
- **The saved base always matches the items (read in the code):** an item that is worn and usable at saving has its bonus in the base, any other has not. The recompute grants the skills in the same call that clears the flag, usability depends only on base attributes, worn items and durability (not on potions), and an item type gets its skills only when it is parsed, loaded, copied or generated (`0x579920`, reached only through the item creation `0x57A5E0`), not while it is worn. A worn item with the flag cleared but no bonus in the base comes only from writing memory (the test save of T1.68-W).
- **Items the re-equip refuses:** `0x41DD70` refuses an item with durability 0 or with requirements not met by the items put on so far (check `0x42B1A0`, slots in the order 0–10). `0x41C610` (call at `0x503ACE`) still enters it into its slot, with the flag cleared, and the last recompute (call at `0x503AFF`) then takes it for applied. Not usable: the skill is lowered; if the hero has learned it himself, the level stays but the base loses points on each load (measured in T1.69-W with Ranger sight: 13 → 12 → 11). Usable (it needed a later slot's bonus; read in the code, not tested in the game): the skill is missing after the load, and taking the item off leaves the bonus in the base.
- **1.34 fixes it:** it sets a global (1.34 `0x6EC75C`) around the same call, and exactly the learn and raise methods of these three skills return at once while it is set. 1.0062A has neither. The 1.34 raise method also skips the skill's level, so a raised level is probably missing after a load.
- **The mod's fix (`src/features/itemskills.h`, `[Fixes] ItemSkills`):** hooks `0x422BC0` and `0x41C610`; puts the saved base values back after the re-equip, sets the flag of every slot the re-equip refused, has those skills granted and puts the values back again. The game's own last recompute then works with settled flags. Different from 1.34, so a raised skill level stays.
- **Already in 1.0062A:** the stats loader `0x559E60` resets base resistances below −100 to 0 and clears the worn-item slots, the same as 1.34.

## Elven Sight and item bonuses do not cancel out (also in 1.34)

When an item lowers Elven Sight by a step (`0x540FE0`), the method subtracts table entries by the *new* step instead of the old one. The table is uneven (2/4/8/10/12), so putting on and taking off an item with Elven Sight leaves part of the bonus behind: from step 2 back to step 1 it adds 4 and removes 2. Ranger sight uses the same code, but its table is all 1. At the top step (value capped at 99) all three skills subtract more than was added. Whether items with Elven Sight exist is not checked.

## Frost ignores resistances

- **The Freeze spell (effect 5) does check:** its tick `0x4D5F00` compares the target's spirit resistance (`+0x34`) with the table `IceResistance` (10/15/20/25/30) and fails if the resistance is at least that high. A spell value of 99 skips the check.
- **The frost effect of weapons and arrows (effect 30) does not:** start `0x4D0930` and tick `0x4D0A20` set the frozen flag (`0x200` in agent `+0x224`) without reading any resistance. Not compared with 1.34.

## Frost deaths: the corpse that never drops loot

- **How dying works:** the die method `0x4188E0` sets `0x80` (dying) in agent `+0x220` and starts the death animation (`+0x2E0`) with the callback `0x414FE0`. The callback calls the die method again, and only that second call makes the corpse and the loot (`0x4160E0`, flag `0x100`).
- **Weak point:** the animation step `0x40E4D0` fires the callback only if the clock equals one exact tick (the last picture, or the first tick after death for some death variants). If that tick is missed, the animation ends without it and the agent stays dying for good: death pose, no loot.
- **What can miss it:** while the frozen flag is set, the draw step `0x42A730` skips the animation but not its clock. Stun (`+0x2AC`) moves the clock along correctly – this fits the report that stun causes it less often.
- **Which tick (read in the code):** normally the last picture of the death animation. If the agent's class has a chance for a second kind of death (class record, agent `+0x228`, field `+0x314` in percent; the die method rolls it and sets `0x100000` in `+0x220`), the callback is due at tick 1 of the animation, or at tick 0 if its first picture lasts only one tick.
- **Assumption, not measured:** that second kind is the one that gets stuck. A target killed while frozen still has the flag in the tick of its death, because only the next frost tick clears it, so the draw step skips animation tick 0 (and tick 1 if the flag stays longer).
- **Open:** the trigger. Both frost ticks clear the flag for a dying target, and they run before the agents in each tick (`0x505BC0`), so by this reading the flag is gone in time. A measurement in the game has to show which tick is lost.
- **How to recognize it:** `0x80` set, `0x100` not set and no animation at `+0x2E0`.

## Charm window opened twice

Both versions name the window after the item ("Internal Charmplate" + number) and look for an open one first (`0x52A3B6`; 1.34 `0x527CFA`), so this looks fixed in 1.0062A.
