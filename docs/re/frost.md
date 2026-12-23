# Frost and resistances

Freeze as a spell can be resisted, frost of weapons and traps cannot. The mod's optional rule: `[Fixes] FrostResistance`, code `src/features/frostresist.*`. Enemies that die frozen: [engine-bugs.md](engine-bugs.md). Addresses are 1.0062A unless marked 1.34.

## In the game

- **The Freeze spell (effect 5) checks:** its tick `0x4D5F00` compares the target's spirit resistance (stats `+0x34`, with everything worn and learned) with the table `IceResistance` (10/15/20/25/30; pointer `[0x6E00A0]`), one entry for every 20 points of the spell's strength, and fails if the resistance is at least that high. A strength of 99 skips the check.
- **The frost effect (effect 30) does not:** start `0x4D0930` and tick `0x4D0A20` set the frozen flag (`0x200` in agent `+0x224`) without reading any resistance. **1.34 behaves the same**, so Larian never changed it.
- **Who uses it:** the freeze trap names effect 30 in the code (strength 20). Hits of weapons and arrows hand over the effect of the charm on the weapon or arrow; that frost arrows carry effect 30 is assumed, not seen.
- **Stun of weapons (effect 59) does check:** its tick `0x4DD740` needs a spirit resistance below `StunSpiritualResistance` (10/20/30/40/50) and then rolls `StunChance` (5/10/15/20/25 %); a hit sets the stun counter for `StunDuration` (10/20/30/40/50 clock ticks). One entry per 20 points of strength, values from `dat\props.000`. The Russian edition calls this effect "Удушье" (choking), so players may write "Choke". Read in the code, not tested.
- **Russian edition 1.0061:** the signatures of `FrostResistance` and `DeathAnimation` do not match its EXE, so neither works there.
- **Every effect starts through one function**, `0x4DF5D0` (`this` = effect manager, one request: effect `+0x04`, target `+0x0C`, flags `+0x10` with 8 = the target is an agent, strength `+0x14`). It returns 0 when an effect does not start, and the callers expect that.

## The mod's rule

At the start of effect 30 on an agent the rule of the spell decides, with the game's own table; a resisted frost does not start at all. Damage of the blow, stun and all other effects stay. Hero and enemies are treated alike. The death animation (`DeathAnimation`) is not touched.

**Off by default:** it changes the balance. Enemies seen at the thieves' house in one save had 0, 28, −56 and 100 % spirit resistance, the hero 8 %. From 30 % on, only strength 99 still freezes; how strong the frost of real weapons is was not measured.

## Tested (T1.88-W; key 1 also T1.89-D)

- Key 0: an orc with 0 and with 100 % is frozen alike, for about 270 clock ticks; so is the hero.
- Key 1: strength 45 freezes at 0 %, not at 100 %; strength 39 freezes at 14 %, not at 15 %; strength 99 always; the trap's strength 20 freezes the hero at 8 %.
- Enemies killed frozen and stunned become corpses in time.
- Forced by the test tool: the resistances, the hits (through the game's own function for weapon effects) and the place. No blow with a real frost weapon, no real trap, no frost arrow.
