# What the bugs taught us

A summary of the bug research for v0.03: how the game is built where it breaks, which kinds of faults come back, and how to find and fix them. Details, addresses and tests stand in the files linked here. How sure a statement is follows from there; what is new in this file is marked.

## In short

- **The game breaks more often in its data than in its program.** Of the 36 faults corrected in v0.03, 24 lie in quest rules (18), dialogs (5) and a region (1), 12 in the program.
- **Most quest faults are not random.** A rule expects an order, a name or a number that does not always come. The game then does nothing, without an error message.
- **Patch 1.34 is a good lead, not the measure.** It has several of these faults itself, and one it makes worse (Trevor).
- **Where the game crashes is rarely where the fault is.**

## How the game is built, seen from its bugs

The engine (`div.exe`) reports what happens as events. The story (`story.000`, run by `OsirisDLL.dll`) answers with rules and calls. Dialogs (`DivDialogSystem.dll`) run by themselves and share only marks, the dialog events, with the story. So a quest can break in any of the three, or between them.

**What is read when, and what a save keeps, decides how a fault can be corrected:**

| Data | Read | In the save | What follows for a fix |
|---|---|---|---|
| Quest rules, `story.000` ([story-files.md](story-files.md)) | at every load, also for a new game | yes, rules included | reaches running games, but stays in their next save, also without the mod |
| Start actions of a goal (INIT) | once, when the goal starts | only their result | running games have them behind them: repair on `StoryStarts`, which comes after every load |
| Dialog lines, `dialogs.div` ([dialogs.md](dialogs.md)) | at every load | no | a correction reaches every game and leaves no trace |
| Dialog state, `dialogs.000` | at every load | yes: events, "seen", "may be offered" | who is stuck already needs a second correction |
| Regions, `region.000` ([regions.md](regions.md)) | once, at the program's start | no | reaches every game, leaves no trace |
| Persons ([engine-bugs.md](engine-bugs.md), [move-scripts.md](move-scripts.md)) | at every load | yes, as a raw copy of memory, with flags and position in their script | a wrong state is saved and comes back |
| The hero's base values ([item-skills.md](item-skills.md)) | at every load | yes, as they are | what was added wrongly once stays for good |

**Rules of the story engine that explain many faults** ([story-fixes.md](story-fixes.md), [story-files.md](story-files.md)):

- A completed goal switches off all its rules, also those that should have cleaned up.
- An open scene blocks saving and holds back every later scene.
- The same name with another number of values is another fact. A mistake there gives no error.
- A rule that starts with an event runs only at that moment; one that starts with a fact runs again when its conditions come true later.
- Killed is not dead: a death reaches the story only with a killer.
- A named object can be shown or hidden only while it lies on the map.
- A dialog link of kind 6 closes a line for good, across saves; kind 1 only for this talk.

## The patterns

### Story, dialogs, regions

| Pattern | Seen at | Question to ask |
|---|---|---|
| **Two names, numbers or forms for one thing** | Slasher (asks for scene 50, stored is 1), Merchants Guild (one value or two), Broken Wheel (two different clues) | Is there anything that sets exactly what this rule asks for? |
| **The hero comes in another order** | Mardaneus, Zaknadrix, Trevor, Tipsix' key, Dr. Elrath's key | What if he does the last step first, or closes the window halfway? |
| **A goal ends too early or never** | the talking tree's storm, the town crier, Slasher | Who cleans up when the goal ends by the other way, for example by a death? |
| **A scene does not give everything back** | Ralph's camera, Zombie Jake, Slasher | Do camera, interface and saving come back on every way out? |
| **A timer instead of the event itself** | Victor and Antoinette, Sir Markham, the vampire's cave | What if the walk, the fight or the text takes longer? |
| **The trigger does not fit what the player sees** | trolls at the bridge, Timmy's scene | Where does the region begin, and does the hero see anything from there? |
| **A quest object is an ordinary object** | Rob's bottle, Dr. Elrath's key, Finnigan's lockpicks | What if he drinks, uses up, drops or sells it? |
| **"Never again" in a dialog** | Zaknadrix, Malachias | Is a line closed for good before the next one is open? |

### Program

| Pattern | Seen at | Question to ask |
|---|---|---|
| **Added twice, or taken away differently than added** | skills from items, on loading and on taking off | Is a value stored finished and then calculated again? |
| **Something is not set or not cleaned up** | death animation (a time never set), `.key` file never closed | Which field does the first step rely on? What is left after a hundred times? |
| **Checked on one way in, not on the other** | split window (button checks, Enter does not), duplication by pausing, Alt+Tab in movies | Which other key, click or window leads to the same place? |
| **What a save holds is trusted** | the guard of Verdistis, weapons from 1.34 | What if the value is outside the table? |
| **A connection is missing altogether** | the volume of movies | Is the setting read there at all? |

## How to search

1. **First make clear what the report says.** Players describe the effect. "The quest takes Finnigan's goods" was a second list of goods that had been there from the start.
2. **Decide on the layer:** no answer in a talk = dialog or event; a person or scene does not come = story or region; wrong values, crash, frozen picture = program.
3. **Compare with 1.34, then test all the same.** A difference is a lead. No difference proves nothing: some of the bugs "the same as in 1.34" occur, and a difference can be without effect (Lain).
4. **Try it outside the game.** Larian's own DLLs for story and dialogs run in a small test program. That checks every order of events in seconds and shows a fault before anything is built. It does not show walking, fighting, sight or pictures.
5. **Look where the value is used, not where it is assumed to come from,** and log it there ([lessons.md](../lessons.md)).
6. **For crashes look for what was wrong before.** `slash1.dll` `+0x1E90` was reached from two quite different causes ([load-leak.md](load-leak.md), [move-scripts.md](move-scripts.md)); it seems to be the way every fatal error ends (assumption). So first look into `error.txt` and at the last steps before.
7. **Chance looks like a cause.** The crash at the guard first seemed to come from our own fix: 5 of 5 sessions with it, none of 3 without. Only the same order of loads, repeated with and without, showed that the memory layout decides.
8. **"Not seen" is not "not there".** Write down the number of tries, what was forced and what was not tried. Persons and items of saves from 1.34 come from the patched game, so they can hide a fault.

## How to fix

- **As small as possible:** one number, one condition, one link. Most story fixes change one to three rules.
- **Compare everything the fix relies on.** Not as expected means: do nothing and log a warning. That keeps other versions, languages and patched games safe.
- **Think of three games:** a new one, a running one before the fault, and one in which it has happened. Often only the first two can be helped; then say so.
- **Correct the condition, not the effect.** Ending a hanging scene by force would lose the steps behind it.
- **Look at the neighbours:** who else uses this function, goal or line? Does a fix for one state open a way around another?
- **Prove it with the key at 0 and at 1** from the same save, and once more after saving and loading.

## What this makes possible

Tried and in use, so later work can build on it:

- **Rules can be added, not only changed.** The goal `AAA_FirstGoal` never ends, and `StoryStarts` comes after every load: together a safe place for rules of our own that also reach running games.
- **The story knows what the hero sees** (`NpcSees`, and the fact `Sees`), where he is (`InRegion`), what he picks up or drops and whom he kills. A scene can wait for that instead of for a timer.
- **Dialogs, regions and traders' goods can be changed at load time** through a temporary copy, without touching a game file.
- **`SceneIsRunning` tells whether saving is possible,** also for features that must not disturb a scene.

## Found with these patterns (new, only read, not tried in the game)

A search through all 4918 rules of the installed story for conditions nothing can ever fulfil gave 16 in 11 goals, the same in 1.34. It finds the fault of Slasher by itself, and shows that no other rule asks for a wrong scene number. The rest:

| Goal | What can never be true | Likely effect |
|---|---|---|
| `Otho Pigs` | asks for `OnePigKilled`, the rules set `OnePigKilledBy` | Otho's attitude does not drop for the first pig; the goal does not end when two different killers each kill one |
| `Gavanariel` | asks for the summoner's stick with two values, everywhere else it has three | the talk does not learn that the hero has the stick, unless another talk has set the mark |
| `Shrimpo` | waits for "Shrimpo attacks", which nothing sets | his fight rules never run |
| `Elrath always active rules`, `Elrath Poor Village` | ask for `ObjectUsed` with one value | none seen: a second rule beside each does the same on another event |
| `Attitude`, `Dialogs2`, `George III`, `Rewards`, `Thievery NPC Action triggers` | marks without anything that sets them | not looked at; probably leftovers |

**Limits of the search:** it knows only facts set by the story itself. Facts the engine might set, events that never come and conditions that exclude each other are not covered.
