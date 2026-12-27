# Skills that miss damage

Passive skills whose text promises damage the game never adds, and the mod's fixes: `[Fixes] TrueShot`, `CrossbowExpertise`, `LightningDamage`, `ShieldExpertise`, `SpearThrow`, code `src/features/skilldamage.*`. Skill objects and texts: [skills.md](skills.md). Addresses are 1.0062A; GOG's `div.exe` has the same code. Patch 1.34 has the same faults, except that the thrown spear was not compared.

A skill's points (`+0x20`) divided by 20 are the entry in a step table of `dat\props.000`; `0x500F10` finds a table by name, `0x5438C0` a skill the hero has by its number (`+0x30`).

## Causes

| Skill (number) | Cause | Tables, steps 1 to 5 |
|---|---|---|
| True Shot (`0x4A`) | The damage of a shot (`0x55A530`, `__thiscall` on the shooter's stats, one caller: `0x41917F`) divides the points by 20 twice, so it always takes the entry of step 1. The random part is never read | `AccuracyDamageBoost` 4/8/12/16/20, `AccuracyRandomDamageBoost` 6/12/18/24/30 |
| Crossbow Expertise (`0x47`) | The function for weapon skills (`0x55C250`) has no case for the crossbow, and shots never call it. The names of both tables do not occur in the EXE. The shorter pause between shots (`0x42B540`) works | `CrossbowExtraDamage` 10/15/20/25/30, `CrossbowExtraRandomDamage` 30/35/40/45/50 |
| Lightning Damage (`0x56`) | The hero's hit (`0x55CA10`) hands effect 26 to `0x4C6500` with 0 as fifth argument. For fire and poison that means "roll the chance", for lightning it means "do nothing" | chance 10/15/20/25/30 %, damage 4/8/12/16/20, random 6/10/14/18/22 |
| Shield Expertise (`0x48`) | Chance and fixed damage of a bash work (`0x55CA10`), the random part is never read | `ShieldBashRandomDamage` 10/15/20/25/30 |
| Thrown spear (Spear Expertise, `0x45`) | The effect (`0x4DDC40`) starts from a fixed 100 and asks for the weapon's damage (`0x55C960`) only if agent `+0x28` is not 0. For the hero it is 0, so the test is probably the wrong way round | `SpearThrowDamageModifier` 60/70/80/90/100 % |

A random part of n adds 0 to n − 1, as elsewhere in the game.

**Left alone:** `HammerDeathblowChance` (1 to 5 %, Hammer Expertise) is loaded in `0x55C250` and never used; what a deathblow should do is not known.

## The mod's fixes

- **True Shot, Crossbow Expertise:** after `0x55A530` the mod adds what is missing. Summoned creatures get the hero's True Shot by the game's own share (skill `0x20`); Crossbow Expertise counts for the hero alone, as all weapon skills do.
- **Lightning Damage:** one byte at `0x55D19F` passes something other than 0, then the game rolls the chance itself. Summoned creatures strike with the chance and damage of step 1 only: the game hands over their step instead of their points and divides by 20 once more. Fire and poison have the same flaw; left as it is.
- **Shield Expertise:** 13 bytes at `0x55D407` call the mod for the damage of a bash.
- **Thrown spear:** the second test (jump at `0x4DDD35`) goes, so the weapon's damage counts, with the bonus of Spear Expertise.
- The signatures do not match the Russian 1.0061.

## Measured (T1.97-D)

Steam Deck, hero against one skeleton (its armour and resistances not looked at), damage = health lost, read from memory. Bow 2–25, crossbow 6–25, short sword 6–14, spears 6–24 and 14–58.

| Case | Original | Fixed |
|---|---|---|
| True Shot, step 1 / 5 | +4 / +4 | +4..9 / +20..49 |
| Crossbow Expertise, step 1 / 5 | nothing | +11..38 / +31..77 |
| Lightning Damage, step 5 | 0 strikes in 78 blows | 18 in 63 blows, 20 to 41 damage |
| Shield bash, step 5 | 36 | 36 + 2..29 |
| Thrown spear, step 1 / 5 | always 60 / 100, both spears | 58 % / about 100 % of a normal blow's average, both spears |

Not measured: steps 2 to 4, summoned creatures, enemies with armour or resistance.
