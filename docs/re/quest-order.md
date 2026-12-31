# Quests blocked by the order of actions

Quests that cannot be finished when the hero does things in another order than the story expects. Read in the rules of `story.000` (1.0062A; the file is the same in all languages and in GOG's edition). How the mod corrects story rules: [story-fixes.md](story-fixes.md). "In the game" below names the tests in [test-results.md](../test-results.md) (`-D` = Steam Deck, `-W` = Windows) and the language.

## The holy weapons (`StoryHolyWeapons`)

Goal `Ancient_Crypt`. The statue in the crypt (`REGION_Holy_Weapon_Statue`) takes sword, dagger and amulet and lets the hero keep one. Four tombs beside it (`OBJECT_Z_Tome1` to `4`) release a mummy each (`NPC_Mummy1` to `3`, `NPC_Greater_Mummy`; agents 431 to 434).

- **Fault:** opening a tomb sets the mark "Mummy in Crypt" 1 to 4, and nothing takes it back. The rule for a hero with all three weapons asks for none of the marks. Its seven neighbours, for a hero who lacks a weapon, ask whether a mummy is still alive (`MummyAlive`), which ends with its death. So whoever opened one tomb before he had all three weapons could never finish the quest: the statue stayed silent. Patch 1.34 has the same fault. Fault or meant so? The book "The Holy Weapons" warns not to disturb the sleep of the guardians in the crypt, but not that the quest is lost by it. For a fault speak the seven neighbours, a statue that falls silent only for the hero with all three, and that the quest never fails but stays open.
- **Change:** the death of a mummy takes its mark away. Four new rules do the same on `StoryStarts` for mummies already dead, which repairs running games. While a mummy lives, the statue is silent as before. A dead mummy does not rise again: the tomb's rule asks for `Dead` too.
- **Known from:** btnialan in Larian's forum (topic 967938).

Checked with the game's own `OsirisDLL.dll` (method: [story-fixes.md](story-fixes.md#checked-without-the-game)): 114 saves are corrected. With the original rules the statue is silent after each of the four tombs, after all four and in a new game, with the corrected ones the choice opens in each case, also after save and load; without an opened tomb both behave alike. In the game: T1.100-D (German), T1.100-W (English, with the weapons handed over).

## Cybu's arrest (`StoryCybuGuards`)

Goal `Cybu Meeting with Ralph II`, scene 69. After the fight Ralph and his two guards walk out, and the scene gives the controls back when all three have arrived (`LeftAbandonedHouse`).

- **Fault:** a guard can die in the fight; his walk never ends, the controls never come back and saving is blocked.
- **Change:** a dead guard counts as gone, one dead before they set out and one who dies on the way.

In the game: T1.101-D and T1.124-D (German), fault and fix for a guard who dies in the fight or while walking off. For a guard dead before the fight only the fault was seen.

## Nemris' statue (`StoryNemrisStatue`)

Goal `Mad_Philo_Statue`, scene 260. The riddles make the hero a story person, whom nobody can attack.

- **Fault:** breaking the riddles off is the only way out that does not take this back. It lasts until some later scene does.
- **Change:** breaking off takes it back, and so does a load for a hero left like that.

In the game: T1.118-D (German), fault, fix and the repair of a running game. After breaking off, the mercenaries in the sewers leave the hero alone, also after save and load; with the fix they attack at once.

## Ralph's private room (`StoryRalphRoom`)

Goal `Ralph`, scene 134: Ralph walks into his room to the hero, only the hero is led out, the door is locked.

- **Fault:** `StartScriptFrame` switches a person's daily routine off (`NoDefaultBehavior`), and nothing in this goal switches Ralph's on again. He stays inside for good. Lost are the report on Elrath, the Duke's murder and his invitation, unless the hero picks the lock. In the saves of a game played with 1.34 he stands there from the first visit until the meeting with Cybu.
- **Change:** he gets the routine back when the hero is out, and on `StoryStarts`. The door stays locked: persons nobody sees do not walk but arrive at once. Not while he is away for Cybu (told of the meeting, quest not ended), and after a load not while he is hostile.

In the game: T1.102-D (German), T1.102-W (English), fault, fix and the repair of a running game.

## The talking tree's gifts (`StoryTalkingTree`)

Goal `Talking Tree`. The branch for Corinna (`OBJECT_Z_Summoner_Stick_True2`) and the alchemist's herb (`OBJECT_Z_Alchemy_Plant7`) appear when a hero with the quest enters `REGION_Talking_Tree`.

- **Fault:** only while the tree is alive, and its death ends the goal. Tree first, quest later: neither ever appears.
- **Change:** two rules in `AAA_FirstGoal`, which never ends, do the same for the dead tree.

In the game: T1.103-D (German), T1.103-W (English, with the repair of a running game).

## The bees' garden (`StoryBeesGarden`)

Goal `Arakand`, scene 262 at `REGION_PU_Exit`. The hero takes the side of Lysandra or Ragon and fights the other one; then his friend comes. Lysandra brings the key to the gate (`OBJECT_Z_Pocket_Universe_Key178`).

- **Fault 1:** the rules ask for `NpcKilledBy(…, NPC_Hero)`. After a last blow by a creature of the hero's nobody comes, and with Ragon's death the only key is missing: the story engine refuses events with a person it does not know.
- **Code:** `0x510100` puts two events into the queue, `NpcKilledBy` (victim, killer) and then, by `0x50C7E0`, `NpcKilled` (victim only). The second one arrives whoever the killer is.
- **Change 1:** the same rule for `NpcKilled`; after the hero's own kill the mark "is dead" is set already. For running games the same on entering the region at the exit with the victim dead; a hero who already stands there after loading has to walk out of it (about a screen's width) and back. Both ask that the friend is alive, because the scene waits for his walk. A death by poison counts too: the repeating damage (`0x4D0590`) reaches `0x510100` with and without a known attacker. Seen on the Deck with poison of the hero's (the effect given by the probe): both events, and Lysandra comes. Without a known attacker, only read. Not covered is the direct hit of a trap without an owner, which raises neither event (read).
- **Fault 2:** the scene at the exit has two marks, "neutral" and "killed". A hero who passed it as neutral and then kills a named bee or wasp starts it again, with persons who are gone or dead. **Change 2:** the rules for "killed" also ask that the neutral scene has not been.
- **Fault 3:** after Ragon's death Lysandra gives the key only with her last line (`Lysandra1`, 16, event `lysandra_gives_key`), and this talk can be closed early. Then she leaves with the key for `LOCATION_unreachable`, the scene never comes again, and the hero cannot get to Antx and out of the garden. Only her very first talk locks the close button. In her other talks with a friend of the bees (lines 14 and 17) the greeting gives the key. Ragon has no key to give: his friend takes it from Lysandra's body. Seen on the Deck (key 178 missing, also after a load).
- **Change 3:** this talk starts with the close button locked (third value 0 of `SetAndStartDialog`), as in [two others](#talks-inside-a-scene-storyscenetalks). Her greeting (line 12) offers one answer only, and that leads to the last line; the other greeting possible here (14) gives the key itself and offers none, so the engine frees the button. Her first talk, the one after the neutral way and those of a hero on Ragon's side have starts of their own and stay as they are.
- **Running games:** a rule on `StoryStarts` helps a hero on her side when she has left and still has the key (`NpcHasObject`): he gets the key, and the event of the reward is set as her last line does. The story then gives the skills "Reflect Missiles" and "Leadership" and closes quest 143. Only a hero whom she wanted to reward can be in this state, because the other greetings give the key at once. Once only: the mark "Lysandra gives key", and the story's own marks for reward and quest.
- **Code:** `TransferBetweenInventories` (`0x513850`, case `0x1C`) looks for the object in the giver's bag only and does nothing but log if it is not there; the place of the giver does not matter.

Change 3, checked with the game's own DLLs. `DivDialogSystem.dll`: at that place every order of answers ends with the key, and for a hero with a wasp and no bee on his account with the reward too, in English and in German, French and Russian, male and female, with the start data and with save 040. `OsirisDLL.dll`, from save 040: on every regular way the calls are the same with and without the fix but for the locked button; a stuck game gets key, skills and quest entry on the first load, the same calls as with the last line, and nothing on the next. 114 saves are corrected.

In the game: faults 1 and 2 with their changes in T1.104-D (German), with a bee of the garden striking the last blow. Fault 1 with a skeleton summoned by the hero in T1.170-D (German): with key 0 nobody comes and there is no key, with key 1 Lysandra comes at once, the gate opens and Antx joins the council (quest 85); games stuck with key 0 recover on entering the region again. Other creatures were not tried. Fault 3 was seen there too; change 3 in T1.136-D (German) and T1.149-W (English): the X is locked, and a stuck save gets key, skills and quest entry on loading, once.

## The wine and the arrest of Anthrabert (`StoryWineMerchant`)

Goals `Anthrabert` and `Verdistis Exploding Cart`. Four small faults around the wine for Corinna (`OBJECT_Z_Summoner_Wine`):

- The arrest moves the bottle into the merchant's room wherever it is, also out of the hero's bag. Now only if the merchant has it and the hero has not (the fact `NpcHasObject` stays with a dead person who has been looted).
- The rule that solves quest 185 ends with the merchant's goal, on the first step into the inn after the arrest. Now a rule in `AAA_FirstGoal` does it, also after a load.
- If he had attacked the hero, the room was locked by `Lock_Direct`; nothing opens it. Now entering the inn after the arrest does. Loading a save made inside the inn is no entering, so the door stays locked until the hero has left the inn and come back (T1.155-D). It is locked only while the hero is outside the room and never again after the arrest, so nobody is shut in.
- The bottle has property 9 (vanishes when used), like Rob's. The story rules take it away on load and on arrival in Verdistis, but only while the bottle lies on the hero's map ([why](story-fixes.md#limits)). On the hero's first step into the inn the story puts it into the merchant's bag, and from then on they do not reach it: in saves 024 (merchant's bag) and 025 (hero's bag) the bottle has the property. There it goes [at the use](story-fixes.md#items-kept-when-used) (T1.159-D, English T1.164-W).

In the game: T1.105-D (German), all four faults and changes.

## Captain Mitox (`StoryMitoxPoison`, `DialogMitox`)

- **Poison for the orcs' well:** given by a rule that starts with a fact, so once. Now again at the end of a talk with Mitox, if the order stands, the well is not poisoned and the hero has none.
- **Explosives:** a dialog fault, see [dialogs.md](dialogs.md).

In the game: explosives T1.108-W (English), fault, fix and the repair of a running game. Poison: the fix in T1.109-W in English. Both with fault, fix and repair in T1.120-D (German).

## Pedro's note (`StoryPedroNote`)

Goal `Pedro_Sewers`. Pedro gets the note for quest 133 (`OBJECT_Z_Broken_Wheel_Scroll124`) and his sword on `PreStartDialog`. Killed before any talk he has neither. He is in the sewers from the burning of the Broken Wheel on, and since `StoryBrokenWheel` his scene waits for a clue, so there is more time to kill him. Now he gets both as soon as the hero sees him, if neither of them has the note yet and they have not talked.

In the game: T1.119-D (German), fault and fix; T1.149-W (English), the fix. Without the fix neither note nor sword on the body; with it both lie beside it, also after save and load, and in the normal scene he gets them once.

## Scenes with a dead person (`StorySceneDeaths`)

Three scenes lock the controls and wait for the walk of a person who can be dead by then; a fourth waits for a blow that somebody else can strike. No rule covers that, so the controls stay locked, and an open scene cannot be saved. Patch 1.34 has the same rules. One key for all four; the mod changes all or none.

| Goal, scene | Waits for | How it can fail to come | Change |
|---|---|---|---|
| `Boratus Cellar`, 264: the wolves thank the hero when door 2 is opened with Boratus dead | the walk of `NPC_Wolf1` | the wolves fought Boratus, and the door is opened again after his death. A wolf who has left already with scene 266 does no harm: scene 264 starts without him and ends after 4 s | the start also asks NOT `Dead(NPC_Wolf1)` and NOT `Triggered("Wolf1 leave")`, as the start of scene 266 does |
| `Zombie Jake Poor Graveyard Cellar`, 107: Elora's thanks | the walk of `NPC_Elora` | only before the hero enters `REGION_poor_graveyard`, where she becomes a story person | no scene without her. A new rule for Jake's death then ends the fight's mark, clears graveyard and cellar as the scene does, and quest 190 has failed |
| `Merchant meeting 0`, 9: Theus calls the hero to the merchants (main quest) | the walk of `NPC_Theus` | he has 134 hit points and is no story person; between the welcome in the castle and this moment | no scene without him. A new rule for leaving Lela's room completes the goal. Another one, for his death while scene 9 is open, ends the scene and the goal as the end of his talk does |
| `Slasher`, 104: Smiruk tries the right axe on Vradnir | `NpcKilledBy(NPC_Vradnir, NPC_Smiruk)` | Vradnir has 1 hit point then; anybody else can strike him | a new rule on `NpcKilled` does the same. A mark, set by both rules, keeps it from running after Smiruk's own blow, which raises both events. The rule for the orcs' attack on the hero ends scene 104 first |

- **The wolves:** nothing depends on scene 264: no quest, no object, no mark that another goal or a dialog asks for. If only the first wolf is dead, the others stay in the cellar, as they do in the original when he dies before Boratus.
- **Quest 190** is to free Elora. It is accepted when Jake takes her away, also with her dead. "Failed" is what the story gives other quests that can no longer be finished.
- **Theus' goal:** its end accepts quest 40, sets seven castle guards aside and starts `Merchant Meeting Castle I`, which sends the merchants to the throne room. His dialog sets nothing. So the main quest goes on; the hero learns of the meeting from the quest log only.
- **The orcs' attack:** the goal `Slasher` has another way out, `SmirukTeamAttack`, when an orc's attitude to the hero falls below 25. It fails quest 12, gives the controls back and completes the goal, but ended only scene 50. If scene 104 was open, before or after Vradnir's death, it stayed open: no saving, and no other scene ever started.
- **Not covered:** the first wolf dying during scene 266, the one right after Boratus' death, still locks the controls (replayed).
- **Running games:** nobody can be stuck in a save, because these scenes block saving. A scene that has been is not started again.

Checked with the game's own `OsirisDLL.dll`: 114 saves are corrected, and with every person alive the calls are the same with and without the fix. Without it each of the four ends with the controls locked, with it none does; for the wolves both cases, and for Elora, Theus and Vradnir also after save and load. After the orcs' attack and after Theus' death on his way the next scene starts again; a second report of his death changes nothing. Only the wolf who has left behaves otherwise in the game than in the replay, where nobody walks.

In the game (German): T1.111-W to T1.114-W, each fault and fix, and the normal course with the fix. Opening the door a second time raises `ObjectOpened` again, and the monologues of the scenes before Elora's end although she is dead. When the orcs attack during Vradnir's last talk, its window stays open until the hero answers; then the fight goes on.

**Looked at, no fault:** `Penumbra` (the death; closing her talk is a fault, see below), `Kistandalius` and `Player_Melville` end with the person's death or go on without him (replayed). In `Patrick` each of the three thugs comes once only: a loan after a repaid one is never overdue, because the mark "paid back" stays (replayed). In `Quentus` and `Second Marked One` the persons are story persons, set aside or invisible until their scene (read).

## Talks inside a scene (`StorySceneTalks`)

Most talks may be closed early with the X. Two of those run while a scene holds the controls, and every rule that ends the scene asks for an event of a later line. Closed before it, the controls stay locked and the scene open, so the game cannot be saved. Patch 1.34 has the same rules. One key for both; the mod changes both or none.

| Goal, scene | Talk | Events that lead on |
|---|---|---|
| `Yarun`, 106 (main quest) | `Yarun_Surrenders`, after the hero has walked up to him in `REGION_ass_guild_yarun_hide` | `yarun_arranges_meeting` |
| `Penumbra`, 257 | `Penumbra`, the first one, when the hero comes near | `penumbra_freed` or `fight_penumbra` |

- **Change:** both talks start with the close button locked, the third value 0 of `SetAndStartDialog`, as 42 other starts in the rules do. Everything else is as before.
- **Why not a rule for the early end:** it would have to choose for the player, free Penumbra or fight her, and Yarun's meeting is needed anyway.
- **No dead end by the lock:** in both dialogs every order of answers ends after a line with one of the events. The engine also frees the button by itself whenever a line offers no answer ([dialogs.md](dialogs.md)), so a talk that has run dry can always be closed.
- **Hit or killed during the talk:** hero and speaker are story persons while it runs, and attacks refuse those (read).
- **Penumbra's second talk**, in the room for the special treatment, can still be closed: its scene goes on with events set before.
- **Running games:** nobody can be stuck in a save, because the open scene blocks saving.

**The same pattern elsewhere:** 207 starts in the rules leave the button free, 135 of them in goals that also lock the controls. For each the ways out were compared with the events of its dialog; only these two have none left after an early end. In the others the controls are given back before the talk, a rule waits for any end, two rules cover "event" and "no event", or the first line locks the button itself (`dialog_disable_close_button`: `Raphiella`, `Zadzarine`, `Ancient_Crypt`, `Corinna_Al_Meara`; `Mad_Philo_Statue` with the first question, before that closing counts as declined).

Checked with the game's own DLLs: `DivDialogSystem.dll`, every order of answers in both dialogs (English, German male and female; for Penumbra also with Corinna's quest accepted), each ends with an event. `OsirisDLL.dll`: 114 saves are corrected; closed early, both scenes stay open for good; on every regular way the calls are the same with and without the fix, but for the locked button before the talk.

In the game: T1.121-D and T1.122-D (German), fault and fix; Penumbra also in T1.149-W (English), the fix. With the lock neither the X nor Escape does anything on the lines with answers, and the X comes back on Penumbra's last line, which has none.

## Varlat's ring (`StoryVarlatRing`)

Goal `Varlat_Verdistis`, scene 224. Varlat, healed in Aleroth, comes to the hero once and gives him `OBJECT_Varlat_Reward` after the event `varlat_gives_ring`.

- **Fault:** the talk can be closed before that line. The rule for the end without the event sends him away as well, and the goal ends: the ring is lost. Patch 1.34 has the same rules.
- **Change:** the talk starts with the close button locked, as in the section above. Every order of answers comes to the ring (`DivDialogSystem.dll`, all four languages), hero and speaker are story persons.
- **Running games:** a ring already missed is not given afterwards; Varlat is gone.

Checked with the game's own DLLs: `OsirisDLL.dll`: closed early, no ring in the original; on the way with the ring the calls are the same but for the locked button, and after save and load nothing comes twice. 114 saves are corrected.

In the game: T1.137-D (German), fault and fix; T1.149-W (English), the fix.

## The dead cellar guard (`StoryCellarGuard`)

Goal `Castle Cellar no entry`, active in the whole game. `NPC_Cellar_Guard_1` stands in the room west of the hall with the stairs to the castle's prison (`jail_up`); the food cellar has stairs of its own elsewhere. The second guard only stands beside him, no rule of the talk names him.

| When | What the rule does |
|---|---|
| hero enters `REGION_stormfist_castle_cellar_entrance`, not a prisoner | mark "cannot enter the cellars", talk `Castle_Cellar_no_entry` |
| the same as an escaped prisoner of this prison (`PlayerInPrison(1)`) | the guard calls the watch, the room's door is locked |
| that talk ends | controls locked, the hero walks out by the script "Hero leave castle cellar entrance" |
| the script ends | controls back, door closed |
| hero leaves the region | door unlocked |

- **Fault:** the orcs kill both guards in the attack on the merchants' meeting (goal `Merchant Meeting Castle II`, scene 10, main quest); before, the first one is a story person and cannot be killed. No rule asks whether he lives, so the dead man talks and the hero is led out. 1.34 is the same.
- **Change:** the first rule also asks that the hero is still Lord Protector (`NOT DialogConditionTrue(protector_player_ends_to_be)`). That mark is set when the attack is over and never taken back; in Chordian's saves it stands from 034 on, together with the guards' deaths. There is a second way to it: the end of `Cleanse COS` runs `SkipSFCastle(1)`, which ends castle goals that are still open by force, and the exit of `Merchant meeting castle III` then sets the mark; should the guard still live, he would no longer refuse the way (only read; in the main quest the attack comes long before).
- **Why not `Dead(NPC_Cellar_Guard_1)`:** during the attack the hero can walk about (read in the rules), and leaving by the gate is barred. Down the stairs is a landing with a locked door (`OBJECT_door_prison_to_sfc`), behind it the prison, the torture chamber and the sewers: whoever opens that door would get out of the castle in the middle of the scene. No key in the start data fits it and no story rule names it; its value of 100 is the highest there is, and lockpicks were not tried. To be safe, everything stays as it was in those minutes.
- **Opens nothing after that:** the free guard room leads to the landing and its locked door, no further (T1.163-D). The hero is thrown out of the castle and could get back in on foot only from below, through that prison and the same door (not walked: T1.143-D); then the main quest itself sends him to the cellars and has the secret door in the prison unlocked.
- **Left alone:** the prisoner's rule. A dead guard still calls the watch there; without the rule the door would stay open to an escaped prisoner.
- **Controls:** the script moves the hero, not the guard, and its end does not ask for him. A guard who dies during the talk or the walk changes nothing.

Checked with the game's `OsirisDLL.dll`, new games (German, English, French, Russian: the same file) and of 1.34, and save 037: guard alive and during the attack, the calls are the same with and without the fix; afterwards no talk, no lock, no script, also after save and load. If the mark is set while the talk is open, the script runs and the controls come back. 114 saves are corrected, among them saves of 1.34 and with the rules of v0.03.

In the game: the fault in T1.161-D, the fix in T1.163-D (German), with the attack on the merchants' meeting; both in T1.164-W (English).

## The key to Nericon's garden (`GardenKey`)

Blake in Rivertown sells the key (`OBJECT_nericon_treasure_key`).

- **Fault, in the data:** a lock has a number, and a key fits every lock with its own. The key, both wings of the garden's gate (`OBJECT_Nericon_Door_left`, `_right`) and one wing of the graveyard's gate (`OBJECT_rich_graveyard_gate2`) have number 14; the graveyard's other wing (`gate1`) has 0, no key fits it. All three wings with 14 are locked at the start, and a key is used up when it opens a lock. So whoever tries the graveyard first loses the key, and the garden stays shut. The gates of Sir Patrick and Sir Dante in Verdistis have number 14 too, but are not locked at the start.
- **Code:** the click on an object (`0x588B00`) looks in the inventory for a key with the lock's number (`0x4AEF00`, only called there), opens the lock and takes the key away.
- **Change (`src/features/objectuse.*`, one hook shared with [Rob's bottle and the wine](story-fixes.md#items-kept-when-used)):** for the graveyard's wing the search finds no key, as for the other wing. The wing is recognized by its name in the story's table of names. Nothing is written into the save. A key already used up does not come back. By players' reports there is a second one (`OBJECT_key_nericons_garden`) in the back room of the potion seller of Ars Magicana, and a lockpick of level 5 opens the garden's gate too.
- **In the game:** T1.110-W (English), fault and fix.
- **Known from:** kiya's list in Larian's forum (2003), lordhoff on GOG and EolSunder on Steam (2016); cause named by Raze (Larian).

**Placed objects** (`objects.x0` to `x4`; found by comparing known objects): records of 28 bytes from offset 20: x, y, z, class (16 bits each), 32 bits of flags, 16 bytes of properties. Bit n of the flags = the object has property n; the values follow one after the other, high byte first, with the sizes of the table at `0x655A98`. Property 4 = number of a key, 5 = number of a lock, 8 = number of the object's name in the story; bit 21 = locked. In memory the flags lie at `+0x30`, the values at `+0x34`.

## Looked at, not changed

From Larian's list of quest breakers of 2003 (kiya's thread) and our own search; read in the rules, 1.34 is the same.

- **Meant so:** a false branch for Corinna; Mpenzak's wagon burns 24 hours after the hero accepted; the bees' anger; the plague (three sick, two cures); the gong and the pyramids (no way back); the sword in the stone; Sir Patrick killed before he gives the armor; the healers leave Aleroth by themselves once the hero is a local hero; Dorian is arrested after the hero covered for him.
- **Prevented by Larian in 1.0062A:** Malcolm's ledger is hidden until Maria has told her story.
- **Not confirmed:** the vampire before Sir Markham; stealing George's herb; the imps' castle before the second warrior quest.
- **Bosses of the final dungeon frozen in their opening scene:** no fault (T1.166-D). Josephina, Moriendor, Iona, Demona, Cornelius and the Demon of Lies: every scene ends and the controls come back.
- **Rak'Sheen's heart** is not lost if his body is not searched: it falls to the ground when he dies and stays there after a change of the map (T1.141-D, one try).
- **Nemris' book** can be sold or dropped, and Otto gives it once. It can be fetched back, so nothing is changed.
- **Shrimpo** does not stop at the graveyard's gate: two rules ask for the mark "Shrimpo attacks", which is set as "Shrimpo attacked". Nothing is blocked; correcting it would change the fight.
- **Tingalf:** two entries of the quest log can stay open (132 if the first note is found after the reward, 187 if he is arrested before his clue). The quests end with their rewards.
- **Quests 7 and 8:** when the healers leave by themselves, `healers_leave_aleroth` is set before `SkipMoveHealers`, which asks that it is not, so quest 8 is not closed. `DialogAlix` closes it in the talk with her.
