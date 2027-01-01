← [Rivellon Renewed](../README.md) · [Configuration](configuration.md) · [Help](help.md)

# All fixed bugs

Every fault of Divine Divinity that the mod corrects, from all versions. The link in the second column leads to the details.

**Contents:** [Quests](#quests) · [Scenes that hang or go wrong](#scenes-that-hang-or-go-wrong) · [Talks](#talks) · [Skills and fights](#skills-and-fights) · [Items, gold and windows](#items-gold-and-windows) · [Crashes, saves and movies](#crashes-saves-and-movies)

**Spoilers:** the list names persons and quests of the whole game.

## Switching a fix off

Every fix has a switch in the section `[Fixes]` of `RivellonRenewed.ini`: `1` = corrected (default), `0` = as in the original. Some switches cover several faults of the same kind. [How to change a setting](configuration.md#changing-a-setting)

A game saved with a corrected story rule keeps it, also with `0` or without the mod.

## Quests

| What went wrong | Fixed in | Switch |
|---|---|---|
| The Broken Wheel: Pedro speaks and attacks too early, the quest cannot be solved | [v0.03](versions/v0.03.md#quests-and-story) | `StoryBrokenWheel` |
| The caravan: Pedro, killed before he could talk, does not have the note you need | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryPedroNote` |
| Commander Ralph is locked in his own private room, nobody can report to him | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryRalphRoom` |
| Ralph's scene does not give camera and controls back itself | [v0.03](versions/v0.03.md#quests-and-story) | `StoryRalphCamera` |
| The meeting with Cybu: no controls any more if one of Ralph's guards dies | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryCybuGuards` |
| Farmer Homer's trolls: no quest if you heard of them from Reginald first | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `DialogHomer` |
| General Alix offers her mission only once if the healers have left Aleroth already | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `DialogAlix` |
| Captain Mitox gives explosives and poison only once | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `DialogMitox`, `StoryMitoxPoison` |
| Nericon's garden: the key also opens the graveyard's gate and is used up there | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `GardenKey` |
| Joram can be killed, although the story needs him | [v0.03](versions/v0.03.md#quests-and-story) | `StoryJoram` |
| Dr. Elrath's key can be used up too early | [v0.03](versions/v0.03.md#quests-and-story) | `StoryElrathKey` |
| The key to the cellar of the Blue Boar Inn is missing | [v0.03](versions/v0.03.md#quests-and-story) | `StoryTipsixKey` |
| Victor or Antoinette comes back to Rivertown for good | [v0.03](versions/v0.03.md#quests-and-story) | `StoryVictor` |
| The town crier's scene plays again and again | [v0.03](versions/v0.03.md#quests-and-story) | `StoryTownCrier` |
| The Merchants Guild cannot be joined for gold | [v0.03](versions/v0.03.md#quests-and-story) | `StoryMerchantsGuild` |
| Rob's bottle vanishes when used, the Thieves Guild stays closed | [v0.03](versions/v0.03.md#quests-and-story) | `StoryRobBottle` |
| Finnigan has almost nothing to sell | [v0.03](versions/v0.03.md#quests-and-story) | `StoryGarthTrade` |
| Finnigan's lockpicks vanish on the ground | [v0.03](versions/v0.03.md#quests-and-story) | `StoryFinnigan` |
| Corinna and the alchemist: branch and herb never appear if the talking tree dies too early | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryTalkingTree` |
| The storm goes on after the talking tree's death | [v0.03](versions/v0.03.md#quests-and-story) | `StoryWeather` |
| Corinna calls the right wine bad | [v0.03](versions/v0.03.md#quests-and-story) | `StoryCorinnaWine` |
| Corinna's wine is lost with the merchant's arrest or when you drink it | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryWineMerchant` |
| The bees' garden: Lysandra keeps the key to the way out, and her reward | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryBeesGarden` |
| The reward is lost if you close the talk early: Marcus, Eleanalessa or Elean, Gavanariel, Finn | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `DialogRewards` |
| Varlat's ring is lost if you close the talk early | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryVarlatRing` |
| Nemris' statue: breaking off the riddles makes you a protected story person | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryNemrisStatue` |
| The holy weapons cannot be handed over if a tomb was opened too early | [v0.04](versions/v0.04.md#the-holy-weapons-can-always-be-handed-over) | `StoryHolyWeapons` |

## Scenes that hang or go wrong

| What went wrong | Fixed in | Switch |
|---|---|---|
| No saving in Zombie Jake's cellar | [v0.03](versions/v0.03.md#quests-and-story) | `StoryZombieJake` |
| Smiruk's scene never ends if the orcs attack | [v0.03](versions/v0.03.md#quests-and-story) | `StorySlasher` |
| Four scenes wait for somebody who is dead: Boratus' wolves, Elora's rescue, the invitation to the merchants' meeting, Smiruk's test of the axe | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StorySceneDeaths` |
| Two talks take the controls away for good if you close them early: Yarun, Penumbra | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StorySceneTalks` |
| Stormfist's dead cellar guard still talks and leads you out | [v0.04](versions/v0.04.md#quests-no-longer-break-by-the-order-of-things) | `StoryCellarGuard` |
| Sir Markham speaks during the ambush of the trolls | [v0.03](versions/v0.03.md#quests-and-story) | `StoryMarkham` |
| The fight at the troll bridge starts out of sight | [v0.03](versions/v0.03.md#quests-and-story) | `StoryBridgeTrolls` |
| Death in the middle of the vampire's scene | [v0.03](versions/v0.03.md#quests-and-story) | `StoryVampire` |
| Little Timmy's scene starts up on the hill, among the orcs | [v0.03](versions/v0.03.md#quests-and-story) | `RegionTimmy` |

## Talks

| What went wrong | Fixed in | Switch |
|---|---|---|
| George's murderer cannot be reported to Mardaneus | [v0.03](versions/v0.03.md#dialogs) | `DialogMardaneus` |
| Dead end in the talk with the imp Zaknadrix | [v0.03](versions/v0.03.md#dialogs) | `DialogZaknadrix` |
| Trevor pays before he has asked for proof | [v0.03](versions/v0.03.md#dialogs) | `DialogTrevor` |
| Malachias takes gold only once | [v0.03](versions/v0.03.md#dialogs) | `DialogMalachias` |
| Joram calls Mardaneus sick after the cure | [v0.03](versions/v0.03.md#dialogs) | `DialogJoram` |

## Skills and fights

| What went wrong | Fixed in | Switch |
|---|---|---|
| True Shot adds the same small damage at every step | [v0.04](versions/v0.04.md#skills-do-the-damage-they-promise) | `TrueShot` |
| Crossbow Expertise adds no damage | [v0.04](versions/v0.04.md#skills-do-the-damage-they-promise) | `CrossbowExpertise` |
| The warrior's Lightning Damage never strikes | [v0.04](versions/v0.04.md#skills-do-the-damage-they-promise) | `LightningDamage` |
| Shield Expertise lacks the random part of its damage | [v0.04](versions/v0.04.md#skills-do-the-damage-they-promise) | `ShieldExpertise` |
| Every thrown spear does the same damage | [v0.04](versions/v0.04.md#skills-do-the-damage-they-promise) | `SpearThrow` |
| Banish lacks the random part of its damage | [v0.04](versions/v0.04.md#three-spells-and-skills-keep-their-promise) | `BanishDamage` |
| Divine Death does nothing to those who resist it | [v0.04](versions/v0.04.md#three-spells-and-skills-keep-their-promise) | `DivineDeathDamage` |
| Embrace Shadows costs the same stamina at every step | [v0.04](versions/v0.04.md#three-spells-and-skills-keep-their-promise) | `EmbraceShadows` |
| The Scorpion Trap's scorpion is several times too strong | [v0.04](versions/v0.04.md#three-spells-and-skills-keep-their-promise) | `ScorpionTrap` |
| Frost weapons freeze with every blow, even the last bosses | [v0.04](versions/v0.04.md#frost-weapons-need-luck) | `FrostWeapons` |
| Your own creatures attack you when you are disguised | [v0.04](versions/v0.04.md#your-creatures-no-longer-attack-you-when-you-are-disguised) | `SummonsInDisguise` |
| Resurrected enemies turn hostile and give experience again | [v0.03](versions/v0.03.md#exploits) | `ResurrectedEnemies` |
| Enemies die without a corpse and loot | [v0.03](versions/v0.03.md#fights-and-items) | `DeathAnimation` |

## Items, gold and windows

| What went wrong | Fixed in | Switch |
|---|---|---|
| Items with skills change the hero's values with every save and load | [v0.03](versions/v0.03.md#fights-and-items) | `ItemSkills` |
| Taking off items with skills changes the hero's values | [v0.03](versions/v0.03.md#fights-and-items) | `ItemSkillRemoval` |
| Items or gold out of negative numbers | [v0.03](versions/v0.03.md#exploits) | `SplitNumber` |
| A stack is lost when splitting is cancelled | [v0.03](versions/v0.03.md#exploits) | `SplitCancel` |
| Items are doubled in a pause | [v0.03](versions/v0.03.md#exploits) | `PauseDuplication` |
| The old sum of gold is shown after a payment | [v0.04](versions/v0.04.md#the-right-gold-after-a-payment) | `GoldAfterPayment` |
| The equipment window closes when a drag that caught no item ends on an empty slot | [v0.04](versions/v0.04.md#the-equipment-window-stays-open) | `EquipmentClick` |

## Crashes, saves and movies

| What went wrong | Fixed in | Switch |
|---|---|---|
| Crash after about a hundred loads in one sitting | [v0.03](versions/v0.03.md#crashes-and-saves) | `LoadFileLeak` |
| Crash when saving a game from patch 1.33 or 1.34 | [v0.03](versions/v0.03.md#crashes-and-saves) | `PatchedSaves` |
| Crash right after loading a game from patch 1.34, if a guard in Verdistis was saved in the middle of a movement | [v0.03](versions/v0.03.md#crashes-and-saves) | `VerdistisPatrol` |
| Crash after a teleport with the cursor on a monster | [v0.04](versions/v0.04.md#no-crash-after-a-teleport) | `HighlightCrash` |
| Black world at a new game | [v0.04](versions/v0.04.md#no-more-black-world-at-a-new-game) | `LoadWindowPause` |
| The game stays paused after saving | [v0.04](versions/v0.04.md#the-game-goes-on-after-saving) | `SaveWindowPause` |
| Movies end with Alt+Tab | [v0.03](versions/v0.03.md#movies) | `MovieAltTab` |
| Flicker and glimpses of the desktop after Alt+Tab; crash in exclusive full screen | [v0.05](versions/v0.05.md#alttab-without-flicker) | `AltTabFlash` |
| Windows says "not responding" after Alt+Tab while the game loads | [v0.05](versions/v0.05.md#alttab-without-flicker) | `NotResponding` |
| Movies always play at full volume | [v0.03](versions/v0.03.md#movies) | `MovieVolume` |

## Still open

Faults we looked for and did not find, and faults that are known but not fixed yet: [v0.03, looked at but not found](versions/v0.03.md#looked-at-but-not-found) and [known and still open](versions/v0.03.md#known-and-still-open). Have you met one that is missing here? [Report it](help.md).
