# Quests blocked by the order of actions

Quests that cannot be finished when the hero does things in another order than the story expects. Read in the rules of `story.000` (1.0062A; the file is the same in all languages and in GOG's edition). How the mod corrects story rules: [story-fixes.md](story-fixes.md).

## The holy weapons (`StoryHolyWeapons`)

Goal `Ancient_Crypt`. The statue in the crypt (`REGION_Holy_Weapon_Statue`) takes sword, dagger and amulet and lets the hero keep one. Four tombs beside it (`OBJECT_Z_Tome1` to `4`) release a mummy each (`NPC_Mummy1` to `3`, `NPC_Greater_Mummy`; agents 431 to 434).

- **Fault:** opening a tomb sets the mark "Mummy in Crypt" 1 to 4, and nothing takes it back. The rule for a hero with all three weapons asks for none of the marks. Its seven neighbours, for a hero who lacks a weapon, ask whether a mummy is still alive (`MummyAlive`), which ends with its death. So whoever opened one tomb before he had all three weapons could never finish the quest: the statue stayed silent. Patch 1.34 has the same fault. Nothing in the game warns of the tombs.
- **Change:** the death of a mummy takes its mark away. Four new rules do the same on `StoryStarts` for mummies already dead, which repairs running games. While a mummy lives, the statue is silent as before. A dead mummy does not rise again: the tomb's rule asks for `Dead` too.
- **Known from:** btnialan in Larian's forum (topic 967938).

Checked with the game's own `OsirisDLL.dll` (method: [story-fixes.md](story-fixes.md#checked-without-the-game)): 114 saves are corrected. With the original rules the statue is silent after each of the four tombs, after all four and in a new game, with the corrected ones the choice opens in each case, also after save and load; without an opened tomb both behave alike. In the game: T1.100-D in [test-results.md](../test-results.md).

## The key to Nericon's garden (`GardenKey`)

Blake in Rivertown sells the key (`OBJECT_nericon_treasure_key`).

- **Fault, in the data:** a lock has a number, and a key fits every lock with its own. The key, both wings of the garden's gate (`OBJECT_Nericon_Door_left`, `_right`) and one wing of the graveyard's gate (`OBJECT_rich_graveyard_gate2`) have number 14; the graveyard's other wing (`gate1`) has 0, no key fits it. All three wings with 14 are locked at the start, and a key is used up when it opens a lock. So whoever tries the graveyard first loses the key, and the garden stays shut. The gates of Sir Patrick and Sir Dante in Verdistis have number 14 too, but are not locked at the start.
- **Code:** the click on an object (`0x588B00`) looks in the inventory for a key with the lock's number (`0x4AEF00`, only called there), opens the lock and takes the key away.
- **Change:** for the graveyard's wing the search finds no key, as for the other wing. The wing is recognized by its name in the story's table of names. Nothing is written into the save. A key already used up does not come back. By players' reports there is a second one (`OBJECT_key_nericons_garden`) in the back room of the potion seller of Ars Magicana, and a lockpick of level 5 opens the garden's gate too.
- **Known from:** kiya's list in Larian's forum (2003), lordhoff on GOG and EolSunder on Steam (2016); cause named by Raze (Larian).

**Placed objects** (`objects.x0` to `x4`; found by comparing known objects): records of 28 bytes from offset 20: x, y, z, class (16 bits each), 32 bits of flags, 16 bytes of properties. Bit n of the flags = the object has property n; the values follow one after the other, high byte first, with the sizes of the table at `0x655A98`. Property 4 = number of a key, 5 = number of a lock, 8 = number of the object's name in the story; bit 21 = locked. In memory the flags lie at `+0x30`, the values at `+0x34`.
