# Summoned creatures that turn on the hero

Why summoned creatures become enemies, and the mod's fix `[Fixes] SummonsInDisguise`, code `src/features/disguise.*`. Addresses are 1.0062A (GOG the same) unless marked 1.34. **Read in the code and in `main\startup\data.000`. In the game (T1.116-W, T1.129-W in [test-results.md](../test-results.md), German) fault and fix were seen as a ghost and with Necro Shift, with resurrected and charmed creatures, and after loading a save made as a ghost; the fix also with a summoned skeleton, among guards and citizens, and against orcs in the middle of a fight. Not tried: mines and trail bombs.** Resurrected enemies that turn hostile when the hero leaves the area are another fault, fixed by `ResurrectedEnemies`.

## Sides

- Every agent has an alignment (`+0x30`). `0x4380A0` says whether one alignment sees an enemy in another; `0x437ED0` changes a relation, for all agents of that alignment. Below 25 of 100 is hostile.
- **Every summoned creature gets its caster's alignment** and his number as master (`+0x1B0`): skeletons `0x4CF280`, demonic aide `0x4CF760`, hardened skeletons `0x4D2AD0`, rats `0x4D58B0`, resurrected enemies `0x4E1D90`, scorpion `0x5451C0`.
- **A blow by the hero does not turn them:** `0x423710` does nothing between agents of one alignment except end a charm, and the fight's tick `0x415C30` drops a target that is no enemy. The same in 1.34.

## The fault: another shape is another side

- The hero's change of shape `0x42BD10` (-1 = back) puts the values of the new class over his own, **its alignment included**; his own come back at the end. For him that is the use of the spell: the enemies take him for one of theirs.
- **Ghost** (class "ghost") and **Necro Shift** (class of the dead enemy) give him the side of the enemies. The creatures he summoned before stay on his old side, and the search for targets (`0x4356F0`, `0x40F740`) does not ask who their master is: they see an enemy in him.
- **Shape Shift** and polymorph (frog, rabbit) are harmless: their sides and the hero's are neutral to each other. In another shape the hero cannot cast (`0x4A5940`), so nothing is summoned with the wrong side.
- 1.34 changes shape in the same way (`0x420050`); whether its creatures ask for the master was not compared.

**The mod's fix** changes no side. While the hero is in another shape (`+0x610`), the test `0x4380A0` answers "no enemy" for the pair of his own side (kept at `+0x42C`) and the one he has taken (`+0x30`), both ways; every other pair gets the game's answer. So:

- he and his creatures leave each other alone, and so do his creatures and everybody of the side he has taken. That holds for charmed monsters too, which stand on his side for the time of the charm;
- his creatures stay friends of guards and citizens, and still fight all other enemies (as a ghost he has the side "Evil npc": orcs, for example, have one of their own);
- his mines (`0x576B20`) and trail bombs (`0x577090`) keep his own side and ask the same test: they do not go off for him, nor for those whose side he has taken, until he turns back. In the original they go off for both;
- **one caller gets the game's own answer:** the start of an attack (`0x423710`) makes two sides that are no enemies yet enemies for good and reports it to the story;
- nothing is saved. `+0x610` and the name of his own side are part of the game's own save, so the fix also works after loading in another shape.

**Why no change of side:** on "Evil npc" his creatures would attack guards, citizens and persons of the quests, and he would get the credit. The start data (896 sides) has none that is neutral to all: "Neutral" and "Neutral npc" are enemies for 239 evil sides, the animals (Animal, Pig, Cow, Frog) for 53 sides of orcs, the other animals have enemies themselves. And a changed side is saved with the agent.

## Meant that way

- **Charm:** the creature gets its old side back when the time is over, or when the hero or one of his side hits it (`0x4D40B0`). Unlike a summoned creature it has no master: Charm does not write `+0x1B0`.
- **Traps:** they go off only for enemies of the one who laid them, but the blast (`0x574440`) hurts everybody near, the hero and his creatures too. The same in 1.34.
- **Hitting a neutral person** makes the whole alignment an enemy.
