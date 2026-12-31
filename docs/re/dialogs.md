# Dialogs and the dialog fixes

The talks with persons are data, read and run by Larian's `DivDialogSystem.dll` (class `CDivDialogSystem`). The mod's code: `src/game/dialogs.*` (reader), `src/features/dialogfixes.*` (fixes). Dialog and event numbers are the same in every language (`dialogids.dat`).

## How the game loads them (1.0062A)

- `localizations\<language>\male|female\dialogs.div` holds every dialog. The exported method `LoadDialogSystem` (folder, callback) reads it at the start and again at **every load of a save** – so a correction there reaches running games too.
- `dialogs.000` of a save holds only the state: which events are set, and per line "seen" and "may be offered". The exported method `Load` (path, returns success) reads it right after the dialogs. So the mod opens lines there only for fixes that the dialogs just read really have.
- Conditions, effects and links of the lines are never saved.

## File format

All numbers are 32 bits, little-endian; a list is its count and its entries.

- **`dialogs.div`:** three numbers, number of dialogs; per dialog its number, number of lines, lines.
- **Line:** id (dialog in the upper, line in the lower 16 bits), text number, "greeting", name of the voice file (length, bytes), two numbers, the lists "events that must be set", "events that must not be set", "events it sets", "events it clears"; then "ends the talk", "once only", priority, order, "may be offered at the start of the game", and the list of links (kind, line id).
- **`dialogs.000`:** version 1; list of events (id, one byte "set") – an event not met yet is missing; list of lines (id, then a byte each for greeting, seen, may be offered).

## How a talk runs

A greeting whose events fit is said first. A line is offered if it is allowed, its events fit and a link has offered it. Choosing or saying a line sets its events and follows its links:

| Kind | Effect on the other line |
|---|---|
| 1 | no longer offered in this talk |
| 2 | offered in this talk |
| 3 | said next |
| 4 | said at the start of the next talk |
| 5 | allowed from now on, and offered |
| 6 | never offered again |

Kinds 5 and 6 are what the save remembers. A talk therefore runs into a dead end when a line closes a question for good (6) before anything has opened (5) the later ones.

**Close button:** the story decides per dialog whether the window may be closed early (third value of the fact `DefaultDialog`; 0 = the story calls `DialogEnableCloseButton` with 0). The lock only takes hold while answers are offered; whenever a line offers none, the window enables the button itself (`0x51D530`, `0x51D700`; the locking call is `0x51BC70`).

## The faults

| Key in `[Fixes]` | Dialog | Fault | Change |
|---|---|---|---|
| `DialogMardaneus` | 95, line 66 | the report on George's murderer needs two events: the murder is solved (504) and the hero knows that George took drugs (503). The second comes only from working for George, so a hero who found the murderer without that can never report him and gets no reward | only 504, as in 1.34 |
| `DialogZaknadrix` | 161 | question 1 (the council) is closed for good by line 19 or 11, but the later questions 3 and 4 need event 4081, which only 11 sets, and are allowed only by 16. Through 19 and 15 the event is missing: only "wrong room" is left. With the window closed after 11 nothing is allowed: a greeting without answers. The imp's part of the council quest is blocked | line 13, which leads to the magic sphere, does it all: closes 1, sets 4081, allows 3 and 4; 11 and 19 close nothing any more |
| `DialogTrevor` | 148, line 20 | the report on Tingalf needs only his guilt (8441, from Lieutenant Robin) and the reward not paid (357). A stranger to the guild whom Trevor never asked for proof can report him and is paid | the line also needs Trevor's request (104, set by line 19); for a Tingalf exposed before it, line 40 follows the request at once, as in the original |
| `DialogMardaneus` | 4025 (`Mardaneus_COS`, in the council), line 10 | the same report with the same two events; it is also offered to a hero who has reported the murderer already | only 504, and not once it is reported (518) |
| `DialogMalachias` | 8006, line 4 | the tale of the gem closes the gold piece (line 2) for good, so the thanks for later gifts (line 8) can never come | the tale closes line 2 for this talk only |
| `DialogJoram` | 159 (`Yoram`), line 27 | the question about the troubles, and with it the sick Mardaneus, is hidden after the cure in lines 31 and 35, but not on the way over "tell me about this village" (36, 37) | line 27 is hidden once Mardaneus is cured (33) |
| `DialogHomer` | 69, line 1 | the question about the farm, the only way to the trolls and quest 18, is hidden once the hero knows of the trolls (241). Reginald sets that event too; then the quest can be neither taken nor reported | hidden by Homer's own quest instead: accepted (16002), refused (16003) or solved (368) |
| `DialogAlix` | 51, line 37 | if the healers left Aleroth by themselves (32), line 37 is the only way to her mission. It closes line 34 for good, and the question about her tasks (2) needs event 144, which only line 32 sets. A hero who refuses or closes the window never gets the mission | line 37 sets 144 too |
| `DialogMitox` | 16, lines 33, 34 | line 33 hands over the explosives and closes line 34, the way to it, for good. A lost barrel never comes back | 33 closes it for this talk; 34 is hidden while the hero has the barrel (237, which the story clears when it leaves his bag) |

| `DialogRewards` | five dialogs, below | the first question is closed for good before the line that gives the reward. Closing the window or saying goodbye in between loses it | the question is closed for this talk only, and for good where the reward is given |

**The five dialogs of `DialogRewards`** (one key; a dialog that looks different stays as it is, the others are corrected):

| Dialog | Question, reward | Lost with it | Lines changed |
|---|---|---|---|
| 94 `Marcus` | 22 ("I was too late"), 25 | first reward, quests 128 and 129; lines 28, 31 and 34 need event 8099 of line 25, so also the final reward of quest 133 | 23. Line 22 hides itself after the reward (8058, 8099) |
| 38 `Eleanalessa` | 26, 35 (picture, event 296) | quest 153 | 27, 29, 31, 33 close the questions 26, 28, 30, 32; 35 closes 26 |
| 201 `Eliyon` (Elean, for a heroine) | 24, 33 | quest 151 | the same: 25, 27, 29, 31; 33 closes 24 |
| 50 `Gavanariel` | 10 (Anthea saved, 8272), 14 (event 8366) | the Bow of Hilfin | 12; 14 closes 10 |
| 47 `Finn` | 18, or 0 if they never spoke of the abbey; 25 (event 531) | 200 gold | 19; 25 closes 18 and 0 |

- **Why not a condition on the reward's event:** the jeweller takes the picture and clears 296 (`Elmer_Vignus`, line 15). The question would come back.
- **Why not the close button:** these are everyday talks; the lock would hold for all of them, and a goodbye loses the reward too.
- **Running games:** closed questions on the way are opened again if no event says that the reward was given: 8058 or 8099; for the picture 296, or one of the necklace's (112 ordered, 111 finished, 297 the hero has it, 295 lover); 8366; 531.

- The council line, Malachias, Joram, Homer, Alix, Mitox and the rewards are faults in 1.34 and the Russian data too; these changes are our own.
- 1.34 moves the event and the closing to line 13 too, but still closes question 1 in line 11; there the story locks the close button (`DefaultDialog` value 0, 1 in 1.0062A).
- **A hero who is stuck already:** `dialogs.000` is corrected while it is read, if question 1 is closed and the hero has not been in the sphere (event 82): without 4081 question 1 is allowed again; with it, and with 3 and 4 both closed, those two are.
- **A hero who has heard Malachias' tale** (event 8329 set, line 2 closed): line 2 is opened again in the same way.
- **Alix and Mitox, running games:** line 34 is opened again in the same way, for Alix if the healers have left (32) and neither 144 nor her mission (70) is set, for Mitox until the supply train is destroyed (238).
- **1.34 and Trevor:** the dialog is the same as in 1.0062A; only the start value "may be offered" of line 20 in `main\startup.v2\dialogs.000` is 0 instead of 1. No link in the data opens the line again, so there the report is missing after the request too; only line 40, offered in the very talk of the request, still leads to the reward. Two saves of a game played with 1.34 are in that state (asked, guilty, not paid, line closed). In a save the mod opens line 20 if it is closed and the reward not paid; its events decide when it is offered. The same helps a hero who ended the talk between line 40, which closes 20, and the reward.
- **No fault: Lain (85, line 37, the key to Coroner's house).** The start value is 0 in 1.0062A and 1 in 1.34, but it decides nothing: line 31 names 32 before 37 as its answer, and only 36 closes 32 and allows 37 in the same step. Random walks through the dialog with both start files (a million steps) gave the same lines and answers everywhere.
- The Russian data (1.0061) has the dialogs of Mardaneus and Zaknadrix right already, Trevor's not.

## The mod's way

1. Both methods are hooked by their exported names, and the DLL's import of `CreateFileA`.
2. The file is read and parsed completely. All lines a fix relies on are compared with what is expected; right already or different means untouched (different: warning in the log). Only the bytes of the faulty lists are replaced, the result is parsed again and every fix must be found in it.
3. While `LoadDialogSystem` runs, the opening of `dialogs.div` opens a temporary copy instead (same places as for the story, [story-fixes.md](story-fixes.md)); for a hero who is stuck, was not paid, has heard Malachias' tale, needs line 34 of Alix or Mitox or has missed a reward `Load` gets a corrected copy of `dialogs.000`. Game files and saves are never written.

## Checked without the game

A 32-bit program (not in the repo) runs talks with the game's own `DivDialogSystem.dll`. The original data gives both dead ends; with the corrected data every order of answers and every point of closing leaves a way on. German, English and French data (male and female) are corrected, 1.34 and Russian ones recognised as right for Mardaneus' first dialog and Zaknadrix, and corrected for the others. None of 51 saves of a game patched to 1.34 is taken for stuck at Zaknadrix; in all 51 Trevor's line 20 is opened, in the 39 from 013 on also Malachias' gold.

- **Malachias:** gold is taken and thanked for in every talk, also with the window closed after the tale, and after the meeting with Boratus. The story takes one gold piece at the end of each such talk.
- **Joram:** in all saves of the patched game from 007 on the question about the troubles is offered before the fix and gone after it; the village text stays. Before the cure, random talks (20,000 steps each) are the same with and without the fix.
- **Council:** with 504 alone the report is offered, leads to 518 and is not offered again; the story then gives the skill "Healing", once. Without 504 random talks are the same.
- **Rewards** (`DialogRewards`): random talks with closing, saving, loading and changing between key 0 and 1. The original data loses the reward of every one of the five; with the key on, in all four languages, none is lost, none given twice, and the question is gone afterwards. `OsirisDLL.dll` pays once also if the event is set twice. In 112 saves nothing is unknown; 45 have Finn's question reopened, among them a player's own game from the lifted curse on (curse lifted, no gold, no question left). In the game: T1.137-D (German), T1.149-W (English), fault, fix and the repair of a running game; Elean, whom only a heroine meets, was not tried.
- **Events the story sets before a talk** ("talks for the second time" 131, attitude, time of day) must be set by hand in such a test, or lines are missing that the game offers.

## Tested in the game (Mardaneus and Zaknadrix: T1.80-D, T1.81-W; Trevor: T1.85-W; same results in both languages; the later fixes on the Deck: T1.86-D)

- **Mardaneus:** with key 0 no line for the report, with key 1 the line, the answers and the reward; not offered again after save and load. Forced: event 503 cleared in a save that had it, the hero set into Tutamun's cellar and to Mardaneus, the talk with Mardaneus started by the probe. Tutamun's talk, which sets 504, ran by itself.
- **Zaknadrix:** with key 0 "wrong room" only (answers by keyboard, nothing forced but the hero's place) and the greeting without answers; both saved. With key 1 both saves go on after loading, a fresh game has no dead end on either way, and the hero reaches the sphere's world. The save has the rules of 1.34, so for the second dead end the probe enabled the close button as 1.0062A does.
- **Trevor:** without the mod and with key 0 a stranger to the guild can report Tingalf and gets 1000 gold; with key 1 he cannot, in a new and in a running game. As a member he gets the request, can say at once that Tingalf is exposed, and is paid; in the right order, also saved and loaded in between, the report is there and pays once, not again after save and load. A save from 1.34 with the reward unpaid: no report without the mod and with key 0, with key 1 the report, the gold, and the quest is solved. A hero paid too early loses nothing: the later request is solved at once. Forced: Tingalf's guilt and the membership (events), the hero's place, and in part the start of the talk.
- **Malachias, Joram, council line (Windows, both languages, key 0 in the English game only):**
  - Malachias, saves 012 and 013: 0 = no answer to give gold after the tale; 1 = offered in every talk, one gold piece taken each time, also after save and load.
  - Joram, save 007: 0 = the question about the troubles is still offered after the cure; 1 = gone. Save 006, before the cure, is unchanged.
  - Council, save 041: 0 = a report already made is offered again, and a missing one stays out of reach; 1 = the reverse, once, also after save and load. Forced for the missing report: two dialog events cleared.
