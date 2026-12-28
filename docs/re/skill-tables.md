# Skills whose step table is not read, or misread

Skills and spells whose text promises more, or something else, than the game does, and the mod's fixes: `[Fixes] BanishDamage`, `DivineDeathDamage`, `EmbraceShadows`, `ScorpionTrap`, code `src/features/skilltables.*`. Passive skills that miss damage: [skill-damage.md](skill-damage.md); there also how steps and tables work. Addresses are 1.0062A (GOG the same). **Read in the code; the scorpion's values come from running the game's own function outside the game. All four were measured in the game with fault and fix (T1.115-W, T1.145-D to T1.148-D in [test-results.md](../test-results.md), German).**

## Causes

| Skill (number) | Cause | Tables, steps 1 to 5 | 1.34 |
|---|---|---|---|
| Banish (`0x1B`) | The tick `0x4D7FF0` kills a summoned creature or gives it the fixed damage; the random part does not occur in the EXE | `BanishDamageTable` 20/24/30/34/40, `BanishRandomDamage` 40/50/60/80/90 | name missing too |
| Divine Death (`0x3A`) | The tick `0x4DCFD0` kills every target with less spirit resistance than `DivineDeathResistance` (10 to 50). All others get nothing: neither damage table occurs in the EXE | `DivineDeathDamage` 100/110/120/130/140, `DivineDeathRandomDamage` 110/120/130/140/150 | names missing too |
| Embrace Shadows (`0x26`) | The hero's stamina update `0x42AF30` takes a fixed 5 per tick while he is in the shadows (`+0x224`, `0x10000000`, set only by this skill's effect `0x27`). That is the entry of step 1; the table's name does not occur in the EXE | `HideInShadowsRate` 5/4/3/2/1 | the same fixed 5 (`0x41F2D0`) |
| Scorpion Trap (`0x24`) | `0x5451C0` writes the entry of `ScorpionHitpoints` into the scorpion's **level** and has its values worked out from it (`0x42E0E0`) | 100/200/300/400/500 | the same (`0x544430`) |

- **Who casts:** no monster was found that casts Divine Death or Banish. Skills and spells are numbered differently: Divine Death is skill `0x3A`, but spell `0x34` (52; name table and `0x4E27B0`, which gives spell 52 the tick `0x4DCFD0`). BlackZombie, BossBlackZombie and the two gold gargoyles have spell `0x3A` (58): bit 58, counted from 0, in the spell masks of their class (64 bits at `+0x14C` and `+0x158`; agent `+0x58` and `+0x64`), and `0x4466A0` tests that bit before it casts `0x3A`. This is a poison cloud (`0x4DD570`, tables `PoisonCloudDamage`, `PoisonCloudRandomDamage`, `PoisonCloudAmount`), seen in the game (T1.154-D). No class and no placed person in the start data has bit 52, and no story rule casts spell 52. The stamina update `0x42AF30` belongs to the hero's own agent class, so Embrace Shadows concerns nobody else.
- **Banish, chance:** the text says that a creature needs spirit resistance above 10 to 50 or dies; the game rolls a die against that number instead. The hero's own creatures always die (seen in the game with a resurrected skeleton). Left as it is.
- **Divine Death spares** persons with a name of their own (number below the agent table's `+0x14`) and those who are dying, dead or not to be killed.

## The scorpion's strength

Measured in the game with a hero of level 29: 89–123 hit points at level 14 (mean 110), 465–682 at 80 (573), 620–848 at 100 (694), 4006–5719 at 500 (5021). The table: average of 2000 runs of `0x42E0E0` with the class values of "Scorpion of death" (the game rolls a little on hit points); on the hardest difficulty the level is at least the hero's.

| Level | Hit points | Offence / defence | Armour | Damage |
|---|---|---|---|---|
| 14 | 99 | 25 / 23 | 59 | 2–25 |
| 32 | 201 | 57 / 54 | 135 | 3–32 |
| 49 | 301 | 88 / 83 | 208 | 4–41 |
| 65 | 402 | 117 / 110 | 275 | 4–49 |
| 80 | 500 | 144 / 136 | 339 | 5–54 |
| 100 | 637 | 180 / 170 | 424 | 6–61 |
| 200 | 1423 | 360 / 340 | 849 | 8–95 |
| 500 | 4185 | 900 / 850 | 2123 | 14–161 |

Other summoned creatures have level 4 to 44, the game's monsters go up to about 50. The table is called hit points, the code and the skill's text take it as the level. So it looks like a mix-up. The skill's text agrees with the code, but Larian's notes on 1.004A say that the trap was made weaker ([patch-134.md](patch-134.md)); by how much is not known. No monster's tactic was found that lays this trap.

## The mod's fixes

- **Banish and Divine Death** change only if the caster is the hero (agent flag `0x40` in `+0x220`, which he keeps in another shape).
- **Banish:** for the tick in which the spell acts, the game reads a copy of its table with the random part added: one roll for each cast, the same for all its targets.
- **Divine Death:** after the tick every target that is still alive gets the damage through the game's own damage method (spirit damage), with a roll of its own. Persons with a name get it only if they are enemies of the hero. That method (`0x417B40`, then `0x55B080` or `0x55AEE0` of the attacker's stats) works out the target's values again (`0x55A460` for monsters: `+0x34` from the base `+0x68` plus boosts) and uses the resistance twice: as the chance in percent that the hit does nothing, and as the percentage taken off a hit that gets through; the other elements work the same way. Measured, 40 casts each: with resistance 17 no effect in 7 and 82 to 83 % of the roll in the others, with 50 no effect in 20 and 50 % of the roll in the others.
- **Banish measured** at steps 1 to 5: 20–56, 25–73, 33–87, 34–112, 41–129.
- **Embrace Shadows:** what the step saves is added to the stamina (`+0x354`, 300 for each point shown) before the update takes its 5. An overloaded hero still loses 10. Measured, standing with full stamina: 78 / 97 / 130 / 195 / 390 s at steps 1 to 5, that is 5 : 4 : 3 : 2 : 1; in the original 78 s at step 5 too.
- **Scorpion Trap:** the lookup of tables by name (`0x500F10`) replaces the five numbers by 14/32/49/65/80, the levels at which the game's formula gives about 100 to 500 hit points. The skill's text reads the same table and shows these levels. Other numbers (a changed `props.000`) are left alone.
- **Russian 1.0061:** the two signatures of Banish match (`0x4CE020`, `0x4CE08E`), but all others are missing, among them those of the shot, which lead to the step tables. So everything stays as in the original there.

## Looked at, no fault or left alone

A name that does not occur in the EXE is only a lead. These do what the text says, because the table's value is the step itself: Detect Traps (`0x5746B0`), Identify (`0x58A88D`), Alchemy (`0x584AC0`), Charm on items (`0x519A90`). Lockpick (`LockPickLevel`, `0x4D0FF0`) and Limbs of Lead (`MagicAttractorDuration`, `0x4DF270`) read their tables.

- **Sanctuary** (`0x59`): the text promises that missiles return with 5 to 25 % of their damage (`ReflectArrowStrength`). The arrow's hit (`0x564220`) hurts the hero as usual and sends a new shot back at the archer (`0x415DC0`) with a fixed 100. That is in the hero's favour; what the 100 comes to in damage was not measured. Not changed.
- **Seeking Flame:** `ExplodeResistance` (5 to 25) is loaded and never used; what "resist" should do beside the fire damage is not known.
