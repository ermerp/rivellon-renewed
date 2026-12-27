# Summoned creatures that turn on the hero

Why summoned creatures become enemies, and the mod's fix `[Fixes] SummonsInDisguise`, code `src/features/disguise.*`. Addresses are 1.0062A (GOG the same) unless marked 1.34. **Read in the code and in `main\startup\data.000`, not seen in the game yet.** Resurrected enemies that turn hostile when the hero leaves the area are another fault, fixed by `ResurrectedEnemies`.

## Sides

- Every agent has an alignment (`+0x30`). `0x4380A0` says whether one alignment sees an enemy in another; `0x437ED0` changes a relation, for all agents of that alignment. Below 25 of 100 is hostile.
- **Every summoned creature gets its caster's alignment** and his number as master (`+0x1B0`): skeletons `0x4CF280`, demonic aide `0x4CF760`, hardened skeletons `0x4D2AD0`, rats `0x4D58B0`, resurrected enemies `0x4E1D90`, scorpion `0x5451C0`.
- **A blow by the hero does not turn them:** `0x423710` does nothing between agents of one alignment except end a charm, and the fight's tick `0x415C30` drops a target that is no enemy. The same in 1.34.

## The fault: another shape is another side

- The hero's change of shape `0x42BD10` (-1 = back) puts the values of the new class over his own, **its alignment included**; his own come back at the end. For him that is the use of the spell: the enemies take him for one of theirs.
- **Ghost** (class "ghost") and **Necro Shift** (class of the dead enemy) give him the side of the enemies. The creatures he summoned before stay on his old side, and the search for targets (`0x4356F0`, `0x40F740`) does not ask who their master is: they see an enemy in him.
- **Shape Shift** and polymorph (frog, rabbit) are harmless: animals are neutral to all sides. In another shape the hero cannot cast (`0x4A5940`), so nothing is summoned with the wrong side.
- 1.34 changes shape in the same way (`0x420050`); whether its creatures ask for the master was not compared.

**The mod's fix:** if the old and the new side are enemies, the hero's creatures (his number as master, his old alignment) change sides with him, and back with him. While he is disguised, his former enemies leave them alone and they do not fight. Not possible without a larger change: that they go on fighting the enemies while he is one of these.

The alignment is saved with every agent. A game saved in disguise with the fix and turned back without it leaves the creatures on the enemies' side.

## Meant that way

- **Charm:** the creature gets its old side back when the time is over, or when the hero or one of his side hits it (`0x4D40B0`).
- **Traps:** they go off only for enemies of the one who laid them, but the blast (`0x574440`) hurts everybody near, the hero and his creatures too. The same in 1.34.
- **Hitting a neutral person** makes the whole alignment an enemy.
