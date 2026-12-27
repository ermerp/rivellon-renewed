# Quests blocked by the order of actions

Quests that cannot be finished when the hero does things in another order than the story expects. Read in the rules of `story.000` (1.0062A; the file is the same in all languages and in GOG's edition). How the mod corrects story rules: [story-fixes.md](story-fixes.md).

## The holy weapons (`StoryHolyWeapons`)

Goal `Ancient_Crypt`. The statue in the crypt (`REGION_Holy_Weapon_Statue`) takes sword, dagger and amulet and lets the hero keep one. Four tombs beside it (`OBJECT_Z_Tome1` to `4`) release a mummy each (`NPC_Mummy1` to `3`, `NPC_Greater_Mummy`; agents 431 to 434).

- **Fault:** opening a tomb sets the mark "Mummy in Crypt" 1 to 4, and nothing takes it back. The rule for a hero with all three weapons asks for none of the marks. Its seven neighbours, for a hero who lacks a weapon, ask whether a mummy is still alive (`MummyAlive`), which ends with its death. So whoever opened one tomb before he had all three weapons could never finish the quest: the statue stayed silent. Patch 1.34 has the same fault. Nothing in the game warns of the tombs.
- **Change:** the death of a mummy takes its mark away. Four new rules do the same on `StoryStarts` for mummies already dead, which repairs running games. While a mummy lives, the statue is silent as before. A dead mummy does not rise again: the tomb's rule asks for `Dead` too.
- **Known from:** btnialan in Larian's forum (topic 967938).

Checked with the game's own `OsirisDLL.dll` (method: [story-fixes.md](story-fixes.md#checked-without-the-game)): 114 saves are corrected. With the original rules the statue is silent after each of the four tombs, after all four and in a new game, with the corrected ones the choice opens in each case, also after save and load; without an opened tomb both behave alike. In the game: T1.100-D in [test-results.md](../test-results.md).
