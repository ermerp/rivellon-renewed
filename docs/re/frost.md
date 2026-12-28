# Frost and resistances

Freeze as a spell can be resisted, frost of weapons and traps cannot. The mod's two optional rules: `[Fixes] FrostResistance`, code `src/features/frostresist.*`. Enemies that die frozen: [engine-bugs.md](engine-bugs.md). Addresses are 1.0062A unless marked 1.34. "Read" = from code or data files, "measured" = seen in the running game.

## In the game

- **The Freeze spell (effect 5) checks:** its tick `0x4D5F00` compares the target's spirit resistance (stats `+0x34`, with everything worn and learned) with the table `IceResistance` (10/15/20/25/30; pointer `[0x6E00A0]`), one entry for every 20 points of the spell's strength, and fails if the resistance is at least that high. A strength of 99 skips the check.
- **The frost effect (effect 30) does not:** start `0x4D0930` and tick `0x4D0A20` set the frozen flag (`0x200` in agent `+0x224`) without reading any resistance. **1.34 behaves the same**, so Larian never changed it.
- **Its length does not depend on the strength either:** 137 effect ticks at every strength (`dat\magic.cmp`, read), measured as about 270 clock ticks = 9 s.
- **Stun of weapons (effect 59) does check:** its tick `0x4DD740` needs a spirit resistance below `StunSpiritualResistance` (10/20/30/40/50) and then rolls `StunChance` (5/10/15/20/25 %); a hit sets the stun counter for `StunDuration` (10/20/30/40/50 clock ticks). One entry per 20 points of strength, values from `dat\props.000`. The Russian edition calls this effect "Удушье" (choking), so players may write "Choke". Read in the code, not tested.
- **Russian edition 1.0061:** the signatures of `FrostResistance` and `DeathAnimation` do not match its EXE, so neither works there.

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

Loose charms use the same records. In the start data and 68 saves only 20, 40, 60 and 80 occur. Unique weapons: Vulcan 40, Nobleman's sword 40, Sword from the Stone 80.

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
- **A running effect** has its request at `+0x0C` and four lengths from `+0x14` on: before, onset, main part, tail. For frost they are 1, 0, 128 and 8 ticks; the block of ice is drawn during the main part. A save keeps them all.
- **One frozen flag for all:** the frost of weapons, the spell and the scenes' own "freeze" message (`0x513B6B`) set the same flag, and each sets it only at its beginning. The end of a frost (`0x4D0B10`) or of the spell takes it away, whoever set it. So in the original the end of one also ends the other.
- **When an effect runs out,** its tick returns 1 and the manager (`0x4D5470`) calls the end function (effect `+0x38`) right after it; with 0 it goes on in the same way without that call. The removal of all effects of an agent (`0x4D3DD0`: new shape, resurrection, a scene) calls the end function directly, without a tick.

## The mod's rules

Both ask at the start of effect 30 on an agent. Damage of the blow, stun and all other effects stay. Hero and enemies are treated alike. The death animation (`DeathAnimation`) is not touched.

- **1 = the rule of the spell**, with the game's own table; a resisted frost does not start at all. As few enemies have between 1 and 30 %, nearly everybody with any resistance is immune, except against strength 99.
- **2 = graded:** 1 % of resistance makes the frost 1 % shorter, and for the time spared the target cannot be frozen again. 0 and less: as in the original; 100 and more: immune; 93–99: at least 10 ticks (0.7 s). The strength does not count.
  - The mod moves the ticks spared from the main part to the tail and clears the frozen flag when the shortened frost is over. The effect itself keeps its 137 ticks, which is the pause; the mod needs no state of its own, and saving in the pause keeps it.
  - **Frozen by something else in the pause** (the spell, a scene): the target stays frozen when the pause runs out. The mod then calls the end function itself and puts the flag back. The removal of effects and a dying target take the flag away as in the original.
  - **Frozen by something else while the weapon's frost still holds:** the thaw ends both, as the end of the frost does in the original, only earlier by the time spared. The flag does not tell who set it.
  - A shortened frost that has let go carries a note of it in its lengths (the first two swapped, 0 and 1), which a save keeps. A frost that missed its thaw because the game ran without the rule meanwhile thaws at once when the rule is back.
  - A game saved with 2 and loaded with 0 or 1: a frost that still holds lasts its full 9 s, the last part without the ice; a target in the pause stays safe from frost until the old effect ends, and that end again takes away the flag of the spell.

Part of a fight of one minute that a target stands frozen, in percent, **calculated** for a hit about every second:

| Resistance | Original | 1, strength 20 | 1, 40 | 1, 60 | 1, 80 | 1, 99 | 2 | One frost with 2 |
|---|---|---|---|---|---|---|---|---|
| 0 | 94 | 94 | 94 | 94 | 94 | 94 | 94 | 9.0 s |
| 17 | 94 | 0 | 94 | 94 | 94 | 94 | 79 | 7.5 s |
| 28 | 94 | 0 | 0 | 0 | 94 | 94 | 69 | 6.5 s |
| 36 | 94 | 0 | 0 | 0 | 0 | 94 | 62 | 5.8 s |
| 50 | 94 | 0 | 0 | 0 | 0 | 94 | 50 | 4.5 s |
| 57 | 94 | 0 | 0 | 0 | 0 | 94 | 43 | 3.9 s |
| 85 | 94 | 0 | 0 | 0 | 0 | 94 | 16 | 1.4 s |
| 100 | 94 | 0 | 0 | 0 | 0 | 94 | 0 | – |

**Off by default:** both change the balance.

## Tested (T1.88-W; key 1 also T1.89-D)

- Key 0: an orc with 0 and with 100 % is frozen alike, for about 270 clock ticks; so is the hero.
- Key 1: strength 45 freezes at 0 %, not at 100 %; strength 39 freezes at 14 %, not at 15 %; strength 99 always; the trap's strength 20 freezes the hero at 8 %.
- Enemies killed frozen and stunned become corpses in time.
- Forced by the test tool: the resistances, the hits (through the game's own function for weapon effects) and the place. No blow with a real frost weapon, no real trap.
- Key 2: only by unit tests, not in the game.
