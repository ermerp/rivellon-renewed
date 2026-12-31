# Frost and resistances

Freeze as a spell can be resisted, frost of weapons and traps cannot. The mod's rule for weapons: `[Fixes] FrostWeapons`, code `src/features/frostweapons.*`. Enemies that die frozen: [engine-bugs.md](engine-bugs.md). Addresses are 1.0062A unless marked 1.34. "Read" = from code or data files, "measured" = seen in the running game.

## In the game

- **The Freeze spell (effect 5) checks:** its tick `0x4D5F00` compares the target's spirit resistance (stats `+0x34`, with everything worn and learned) with the table `IceResistance` (10/15/20/25/30; pointer `[0x6E00A0]`), one entry for every 20 points of the spell's strength, and fails if the resistance is at least that high. A strength of 99 skips the check, but its start cuts the effect to 8 ticks (read); tried with the test tool it did not freeze at all. No step of the skill has 99.
- **The frost effect (effect 30) does not:** start `0x4D0930` and tick `0x4D0A20` set the frozen flag (`0x200` in agent `+0x224`) without reading any resistance. **1.34 behaves the same**, so Larian never changed it.
- **Its length does not depend on the strength either:** measured on the Deck 3.7 s while the hero stands, 2.8 s while the hero walks, 3.0–3.7 s in a fight, the same at −31, 0, 50 and 100 % resistance. Blows neither end nor shorten it, and a frozen target takes no more damage. By `dat\magic.cmp` it should be 137 ticks (read); see "Time" for the difference.
- **Stun of weapons (effect 59) does check:** its tick `0x4DD740` needs a spirit resistance below `StunSpiritualResistance` (10/20/30/40/50) and then rolls `StunChance` (5/10/15/20/25 %); a hit sets the stun counter for `StunDuration` (10/20/30/40/50 ticks, 0.3–1.7 s at 30 a second). One entry per 20 points of strength, values from `dat\props.000`. The Russian edition calls this effect "Удушье" (choking), so players may write "Choke". Read in the code, not tested.
- **Russian edition 1.0061:** another compile. Of the four places `FrostWeapons` needs, only two are found, the end of a frost (`0x4CFCB0`) and the end of the spell, so the rule does not work there and the log warns. `DeathAnimation` does not work there either. GOG's Russian edition has the code of 1.0062A.

## Time

**Effects count world steps, neither drawn frames nor real time** (read; "tick" in this file means such a step, unless it says frame):

- The setting `game rate 40 fps` (config, `[[0x65B3D0]+0x40]`) sets the least length of a step, 25 ms. `0x505A20` asks once per drawn frame whether it is over; `0x505BC0` then runs exactly one step (among others all effects, `0x4D55C0`). Steps missed in a slow frame are not made up.
- **While the hero moves,** the game waits until the 25 ms are over: 40 frames and 40 steps a second.
- **While the hero stands,** frames are drawn freely, and a step begins with the first frame after 25 ms. So it takes a whole number of frames, and the screen's frame rate decides (table calculated; 90 and 40 seen on the Deck):

| Hero | Frames a second | Frames per step | Steps a second | 137 steps | 111 steps |
|---|---|---|---|---|---|
| stands | 30 | 1 | 30 | 4.6 s | 3.7 s |
| stands | 60 | 2 | 30 | 4.6 s | 3.7 s |
| stands | 90 | 3 | 30 | 4.6 s | 3.7 s |
| stands | 144 | 4 | 36 | 3.8 s | 3.1 s |
| moves | 40 | 1 | 40 | 3.4 s | 2.8 s |

- **This is the original's own loop;** the mod does not touch it. Everything counted in steps stretches alike: frost, the Freeze spell, poison, curses, polymorph, and stun (its counter is lowered in the agents' update `0x42A2F0`, `0x42D0E0`; that this runs once per step is inferred).
- **Measured on the Deck** (90 frames a second standing): Freeze spell 4.24 / 8.23 / 16.2 / 20.2 s at steps 1 / 2 / 4 / 5, which is `IceDuration` 3 / 6 / 12 / 15 × 40 plus 7 steps at 30 a second; a poison bite every 0.5 s = 15 steps. Both fit.
- **Open: the frost of weapons lasts 111 steps on the Deck** (333 frames standing, 111 walking), not 137. On the PC the test tool counted about 270 frames; at 60 a second, which that log does not state, these are 135 steps and fit. 16/16/64/16 = 112 steps, the game's lengths for an effect without a record in `dat\magic.cmp`, would fit the Deck, but the record is there and the file is the same (not proven). The mod's rule writes lengths of its own, so it does not depend on this; its debug line "thaws after … steps" shows whether anything ends a frost early.
- **The test tool's clock counts drawn frames,** so its numbers are neither steps nor a fixed part of a second.

## Who freezes whom (read)

- **Melee weapons of the hero and of party members, at every hit.** The hit (`0x55CA10`) hands the attacking charms of everything worn to `0x4C6500`. The charms for fire, poison, spirit and frost work at every hit; lightning, deathblow and stun roll a chance (the warrior's passives for fire and poison do, too). Fire, lightning and spirit do their damage at once, poison in bites over time; each asks for its resistance, frost does not, and it does no damage of its own.
- **Monsters do not freeze the hero with weapons.** Hits on the hero (`0x55D610`, `0x55DBA0`) only look for charms in the target's own gear that answer a blow, and frost is none of them.
- **Bows and crossbows never carry frost** (the generator excludes them), and an arrow's hit (`0x564220`) only hands over poison. **Frost arrows** of the skill do spirit damage and do not freeze.
- **The freeze trap** (class "Freeze", `0x4FD8C0`) starts effect 30 with strength 20 through `0x429950`, but only on agents whose type byte `+0x218` is 1: hero and monsters, not ordinary persons.

## How strong the frost of weapons is (read)

`dat\itemgen.cmp` has five suffixes with frost, all equally frequent:

| Suffix | Strength | From item level |
|---|---|---|
| of cold | 20 | 10 |
| of snow | 40 | 20 |
| of hail | 60 | 30 |
| of frost | 80 | 40 |
| of ice | 99 | 50 |

**"of ice" never turns up**, so 80 is the strongest frost in play (see below). There are no loose frost charms: the 50 kinds in `dat\itemlink.dat` are applied through a number in the generator's record, and no record of a weapon effect has one. In the start data and 68 saves only 20, 40, 60 and 80 occur. Unique weapons: Vulcan 40, Nobleman's sword 40, Sword from the Stone 80.

**The generator** has one list, `dat\itemgen.cmp`, for all prefixes and suffixes of weapons and armor: 306 entries, sorted by level. `0x5788D0` draws from it, for `0x579260` (normal items) and `0x5796B0`.

- **It never gives the last entry:** before it accepts an entry it looks at the one after it (`0x578A1B`, `0x578A27`), and without a next entry that fits the item level the item gets nothing. "of ice" is the last of all, so it can never be drawn, at any level.
- **The last entry of every other level** comes only when the item level reaches the next level in the list, so mostly one or two levels late; the longest delay is "of master explosions" (42, from 50 on). The strongest entries of the other elements have level 40 and are not affected for good, "of doom" (Deathblow, 50) neither.
- Whether functions for other lists look ahead in the same way has not been examined.
- **The item level** is the level of the killed monster, of the trader, or for chests of the highest living monster within 512 of the hero (without one, the hero's own); special rewards at least the hero's level. Spawn points whose kills can drop the grades 20 / 40 / 60 / 80 / 99, by level: 84 / 63 / 38 / 22 / 0 %.
- In one English game of 51 saves the first weapon with 20 came at hero level 23, 40 at 24, 60 at 45, 80 at 36 (Sword from the Stone) and 50.

## Spirit resistance of the enemies (read)

8861 spawn points of the start data with 382 classes. Monsters in saves have exactly the value of their class (270 kinds compared). Share of the spawn points in percent:

| Level | 0 or less | 1–29 | 30–69 | 70–99 | 100 and more |
|---|---|---|---|---|---|
| 1–8 | 6 | 39 | 0 | 0 | 56 |
| 9–16 | 55 | 8 | 0 | 0 | 37 |
| 17–24 | 47 | 0 | 46 | 0 | 7 |
| 25–32 | 20 | 0 | 17 | 0 | 63 |
| 33–40 | 54 | 0 | 25 | 0 | 21 |
| 41 and more | 13 | 1 | 16 | 0 | 70 |
| all | 34 | 7 | 18 | 0 | 41 |

- Below 0: orcs (−56 to −66), lizards (−50), stone gargoyles (−31), imps (−10). 17–40: corpses, zombies, trolls. 50–57: the undead of the late game. 100: rats, spiders, wasps, wolves, snakes, ghosts, liches, gold and crystal gargoyles, sand demons.
- **Most bosses have 0** (Demon of Lies, Moriendor, Demona, Kroxy), so no rule that asks for the resistance keeps them from being frozen.
- The hero in 51 saves of one game: 0 to 15 up to level 45, 85 from level 47 on.

## How effects run

- **Every effect starts through one function**, `0x4DF5D0` (`this` = effect manager, one request: effect `+0x04`, target `+0x0C`, flags `+0x10` with 8 = the target is an agent, strength `+0x14`, ticks left `+0x3C`). It returns the running effect, or 0 when an effect does not start, and the callers expect that. A second frost on a target is refused while one runs.
- **A running effect** has its request at `+0x0C` and four lengths from `+0x14` on: before, onset, main part, tail. For frost they are 1, 0, 128 and 8 ticks by `dat\magic.cmp`; the block of ice is drawn during the main part. A save keeps them all.
- **One frozen flag for all:** the frost of weapons, the spell and the scenes' own "freeze" message (`0x513B6B`) set the same flag, and each sets it only at its beginning. The end of a frost (`0x4D0B10`) or of the spell takes it away, whoever set it. So in the original the end of one also ends the other.
- **The frost of a weapon cuts the Freeze spell short** (measured: a spell of 20.2 s let go after 10.6 s, 3.7 s after the blow); the spell's damage still comes at its own end.
- **When an effect runs out,** its tick returns 1 and the manager (`0x4D5470`) calls the end function (effect `+0x38`) right after it; with 0 it goes on in the same way without that call. The removal of all effects of an agent (`0x4D3DD0`: new shape, resurrection, a scene) calls the end function directly, without a tick.

## The mod's rule

It works where a blow hands its charms to the target (`0x4C6500`, `this` = `0x6DFE18`; attacker, target, effect, strength, two more). Traps start their frost through `0x429950` and never come there, so they stay as in the original. Only the safe time asks who is hit.

| Strength | Chance | Steps frozen | Standing |
|---|---|---|---|
| up to 39 | 20 % | 45 | 1.5 s |
| 40–59 | 30 % | 65 | 2.2 s |
| 60–79 | 40 % | 90 | 3 s |
| 80 and more | 50 % | 110 | 3.7 s |

- **Resistance:** chance and length each times (1 − r/2), r = spirit resistance from 0 to 100 %.
- **Safe time:** counted from the thaw, as long as the frost was; twice as long for a person with a name of their own. A blow while frozen or safe does nothing.
- **A name of their own** = agent number below the agent table's `+0x14`, the mark by which Divine Death spares somebody ([skill-tables.md](skill-tables.md)). The number is 850 in the start data and in every save read; from there on stand the monsters that spawn points create (read).
  - **All bosses of the story have it:** Moriendor, Demona, Cornelius, Josephina and Iona in each of their forms, the Demon of Lies, Kroxy, the dragons, the Troll King, the Succubus and others. So have ordinary enemies that Larian placed one by one: 42 orcs, 25 mummies, 8 trolls, 17 assassins, guards and soldiers. They keep the long safe time.
  - **Strong monsters from spawn points do not,** although their class is called a boss: the crystal and gold gargoyle bosses (2400 to 3000 life) and the boss of the red knights. They have the short one.
- **Strengths in between count as the lower grade,** as in the game's own tables. Only 20, 40, 60 and 80 occur. 99 equals 80: more would last longer than the original's 111 steps.
- **Several frost charms:** the game hands them over one after the other. All of one blow (same attacker, target and step) share one roll, so the strongest decides in any order.
- **The clock** is the game's own count of world steps, the first number of the object behind `[0x658C1C]`; `0x50BF40` raises it once per step, and a save keeps it.
- **A frost that takes effect is the game's own** (effect 30), with lengths written by the mod: 1, 0, the rest and 8. So it does not matter which lengths the game took from `dat\magic.cmp`.
- **The Freeze spell:** a blow on a target it holds does nothing. If a frost ends while the spell holds the target, the target stays frozen; that also goes for the frost of a trap. A resisted or ended spell holds nobody.
- **A Freeze spell that ends leaves a running frost alone.** In the original a resisted spell thaws whom a weapon or a trap has frozen: its tick ends it, and its end (`0x4D60E0`) takes the common mark away. With the rule the target would then have been free but without new frost until the safe time was over.
- **Saving:** a frost keeps its shortened length in the save and ends by itself, also without the mod. The safe time is only in memory: after loading a target can be frozen a little earlier. A frost saved by the original lasts its full length.
- **Off (0):** no code of the game is changed.

Part of a fight that a target **with a name of its own** stands frozen, in percent, for 8 and for 60 seconds, **calculated** for 1.7 landed blows a second (measured on the Deck). In the same way the original comes to 91; measured there: 93–96 on a stone gargoyle at −31, 0, 50 and 100 % resistance, Moriendor 94, Demon of Lies 76 (misses, and he moves).

| Strength | 0 % and less | 28 % | 100 % |
|---|---|---|---|
| 20 | 23 / 21 | 20 / 18 | 10 / 10 |
| 40 | 28 / 27 | 27 / 25 | 16 / 16 |
| 60 | 37 / 30 | 32 / 29 | 23 / 21 |
| 80 | 46 / 32 | 40 / 31 | 26 / 25 |

In a long fight it cannot get far beyond a third, however fast the blows, because the safe time is twice the frost.

**Everybody else** (calculated, 1.7 blows a second, long fight, hero standing): percent of the time frozen, and seconds from the thaw to the next frost. In brackets the same with the long safe time.

| Strength | 0 % | 50 % | 100 % |
|---|---|---|---|
| 20 | 26, 4.2 s (21, 5.6 s) | 20, 4.6 s (16, 5.8 s) | 11, 6.3 s (10, 7.1 s) |
| 40 | 36, 3.9 s (27, 6.0 s) | 29, 3.9 s (22, 5.6 s) | 19, 4.6 s (16, 5.7 s) |
| 60 | 42, 4.2 s (29, 7.2 s) | 37, 3.9 s (27, 6.2 s) | 26, 4.2 s (21, 5.6 s) |
| 80 | 45, 4.6 s (31, 8.2 s) | 40, 4.1 s (29, 6.8 s) | 32, 4.0 s (24, 5.8 s) |

Here the limit is half of the time; three times as many blows reach 39 to 48 % at 0 %.

## Tested

- The original (T1.88-W): an orc with 0 and with 100 % is frozen alike, for about 270 drawn frames; so is the hero. Real blows with a frost weapon (Nobleman's sword) on the Deck.
- Enemies killed frozen and stunned become corpses in time (T1.88-W, T1.89-D).
- The mod's rule (T1.126-D, German, hero standing, resistance 0; blows given by the test tool in the weapon's way):

| Strength | Frozen / rolls | Measured | Rule | Steps | Seconds |
|---|---|---|---|---|---|
| 20 | 74 / 404 | 18 % | 20 % | 45 | 1.4–1.5 |
| 40 | 69 / 272 | 25 % | 30 % | 65 | 2.1–2.2 |
| 60 | 78 / 187 | 42 % | 40 % | 90 | 2.9–3.0 |
| 80 | 112 / 246 | 46 % | 50 % | 110 | 3.0–3.7, mean 3.5 |

- Strength 80 at 50 % resistance: 62 of 179 (35 %, rule 37.5), 83 steps; at 100 %: 70 of 271 (26 %, rule 25), 55 steps. Safe time always twice the steps, as the rule then was for everybody. With the hero sent about by clicks the 110 steps took 2.7–3.4 s, mean 3.1.
- Two charms share one roll in either order; a trap's frost works in the safe time; the Freeze spell keeps its 20.2 s and its damage before, during and after a weapon's frost, and one that is resisted leaves the frost alone; saved while frozen or safe as described above.
- **Real blows with the Nobleman's sword (40):** a stone gargoyle hit without a break for 31 s was frozen for about 30 % of the time (with the long safe time). Killed while frozen: 2 of 2 died, thawed and gave experience as usual.
- **Safe time once the frost for ordinary enemies (T1.162-D, German, hero standing, resistance 0; blows given by the test tool every 0.4 s):**

| Strength | Who | Frosts | Steps frozen / safe | Shortest time from thaw to frost |
|---|---|---|---|---|
| 80 | eight ordinary enemies | 57 | 110 / 110 | 3.68 s |
| 80 | two crystal gargoyles beside Moriendor | 15 | 110 / 110 | 3.69 s |
| 80 | Demona | 5 | 110 / 220 | 7.72 s |
| 80 | Moriendor | 5 | 110 / 220 | 7.61 s |
| 80 | four orcs placed by Larian | 10 | 110 / 220 | 220 steps or more |
| 20 | eight ordinary enemies | 96 | 45 / 45 | 1.68 s |
| 20 | the two crystal gargoyles | 9 | 45 / 45 | – |
| 20 | Demona | 9 | 45 / 90 | 3.02 s |
| 20 | Moriendor | 3 | 45 / 90 | – |

- **Real blows with frost 80** on one ordinary enemy (lizard mage, resistance 0 and endless life forced), one run of 91 s without a break, 1.5 blows a second: 11 of 32 rolls froze, frozen for 44 % of the time (calculated 45), 3.5–7.1 s from thaw to frost. Saved while frozen and while safe: as described above, one try each.
- **Bosses (T1.127-D), real life and blows, frost 40, one fight each way,** the hero set beside them and immortal: Moriendor frozen 94 % of the time in the original, 36 % with the rule (2 of 3 rolls); he now hit the hero 4 times for 259 of 1133 life, before not once. Demon of Lies 76 % and 9 % (2 of 16 rolls, an unlucky run); he hit the hero 15 times for 420, his helpers did much more. Too few fights for an average.
- With 0: 5 of 5 blows freeze for 3.7 s, whatever the strength.
- **On Windows (T1.150-W, English):** strength 80 at 0 %: 24 of 45 (53 %), 110 steps in 3.9–4.4 s, mean 4.2 s. Real blows with 40: 5 of 17, 65 steps (2.4 s) at 0 %, 49 steps (1.9 s) at 50 %. With `FrostWeapons=0` 6 of 6, 4.7–4.9 s. Longer than on the Deck: only 26 steps a second, at 36 to 54 frames.
