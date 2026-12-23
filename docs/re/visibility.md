# Visibility of persons (hero's sight range)

Why persons vanish on large screens, and where the game decides it. Addresses for 1.0062A (`game-version.md`); code must find them by signature (rule 8).

## Observation

At 1920×1080 an NPC in front of a house door disappeared when the view moved and she was ≈450–500 px left of the screen center, while the ground under her was still drawn (human's play session). The cut-off is **not** a screen-size constant: the world and sprite code use the real resolution (globals `0x64D9B8` width / `0x64D9BC` height, 640×480 only as static default). It is the hero's **sight range**, a game value.

## How it works

- **Agent table:** the global `0x658D50` points to the agent manager; `+0x0` is a list of agent ids, `+0x4` its count (the "Visual agents" number of the debug info line, `0x4AB750`), `+0xC` the id → agent object table, `+0x14` a count used as the upper bound for story events.
- **Position of an agent:** x = `+0x04` + `+0x1C`, y = `+0x08` + `+0x20` (world units; a tile is 32 units, used by `>> 5` in several places). Level/map id at `+0x284`; two agents on different maps never see each other.
- **Distance `0x40ECB0`:** an integer approximation of the straight-line distance (larger axis plus fixed fractions of both axes, no square root) between two points.
- **Sight range:** the observer's stats object (agent `+0x2C`) field `+0x20`, multiplied by 32 → the range in world units, so one sight point is one tile. Its current value is a sum (below); measured values: next section.
- **How the current sight is built** (stats code around `0x55A2A0`–`0x55BC80`): the stats object keeps base values (`+0x48`…`+0x68`) and current values (`+0x14`…`+0x34`); a recompute copies the base sight `+0x54` into the current `+0x20`, then adds the active modifiers (a list of 20-byte entries, type 4 = sight, `0x55A032`/`0x55A0F2`) and the bonuses of the eleven equipment slots (`0x55BC41`); sight never drops below 1.
  - **Two skills raise the base** `+0x54`, so they reach the current sight through the recompute. Each looks up its table in `dat\props.000` (`file-formats.md`) at index skill value / 20 and adds that entry when learned and for every further 20 points when raised (raise code walks the steps and adds each one; lowering subtracts them again):
    - **Elven Sight** (DE "Elfenblick", warrior ranger skill `CWarriorRangerSkill_IncreasedRange`): table `IncreasedRangeBoost` = 2, 4, 8, 10, 12 (learn `0x540F30`, raise `0x540FE0`). Its skill text speaks of a "factor", but the code adds tiles.
    - **Ranger sight** (DE "Blick des Waldläufers", `CSurvivorTalentSkill_Rangersight`): table `RangersightBoost` = 1, 1, 1, 1, 1 (learn `0x544CA0`, raise `0x544B80`).
    - How the hero agent is reached there: player object `0x658C04` `+0x4B4` → party list → first entry's agent id → agent table (`0x658D50` `+0xC`).
    - The Elven Sight level in the skill objects, the skill manager and the skill texts: [skills.md](skills.md).
  - Items and potions with "+X to sight" (text ids 38/39, 434/435) feed the modifier and slot sums.
  - Scripts set an NPC's sight directly: the script command `set sight #` and the agent's sight states (words of the move script, [move-scripts.md](move-scripts.md)) write `+0x20` (`0x434E19`; debug line "Npc %s changed sight to %d" with the developer flag).
  - True Sight (`TrueSightRange`) and Blind (`BlindSightLost`, a sight modifier of minus a share): [skills.md](skills.md#true-sight-and-blind-against-the-larger-sight-2026-11-28). Wizard's Sight (`WizardEyeDuration`) with its picture `CEagleEyeSpell` ("Eagle Eye") opens roofs and asks no sight: [skills.md](skills.md#wizards-sight-and-eagle-eye-against-the-larger-sight-2026-11-28); `DivineEyeDuration` (unused divine skill) not traced.
- **Sneaking targets:** if the target has flag `0x20` in its agent flags (`+0x220`), the range drops to a half by day and a quarter at night (hour < 5 or > 22; hour from `0x50BFE0` = game clock mod 24). The only code that sets the flag is the Survivor's special move, sneaking (class `CSpecialMove_Survivor`, vtable `0x609394`; checked 2026-11-28): its toggle (slot 1, `0x4422C0`; the move object holds the agent's index at `+0x04`, on/off at `+0x08`) sets the flag, halves the agent's walk speed byte `+0x217` and starts animation `0x34`, and clears both when switched off; its tick (slot 0, `0x442270`) takes 5 from the agent's sneak reserve `+0x354` and ends the move at 0. An agent update around `0x42B0F1` also changes the reserve (capped at stats `+0x90` × 300, reserve / 300 written to stats `+0x8C`; not traced further). So no monster or NPC carries the flag: the day/night cut applies only to others seeing the sneaking hero; the hero's own sight never changes by day or night. Other readers: the animation choice (`0x42732C`) and a target check that skips a sneaking target the observer does not see as an enemy (`0x415D48`). Lead: OpenDivine `re_docs/agent.md` (bit `0x20` "concealed", named by its effect). In play (memory probe, 2026-11-28): a new Survivor's right click sets the flag and halves the walk speed byte (4 → 2, running 8 → 4), the hero crouches and keeps his light circle; the reserve `+0x354` is the stamina it drains.
  - **Embrace Shadows is a different hiding** (skill `CSurvivorThiefSkill_Shadows`, vtable `0x61B8FC`, any class; drain `HideInShadowsRate` 5/4/3/2/1): it sets flag `0x10000000` in `+0x224` – the bit the perception scan skips like invisibility – so enemies do not see the hero at any range, and the light circle goes out while the hero is drawn see-through. It ends when the hero attacks or steps into a torch's light (seen in play, 2026-11-28; the light test itself not traced). Its learn method (slot 2, `0x544ED0`) only stores the step and the drain rate.
- **Line of sight `0x56FBC0`:** after the distance test the game checks that nothing blocks the straight line between both points. Targets with flags `0x10000100` in `+0x224` (dead/hidden) are never visible.

Three functions apply this rule:

| Function | Observer → target | Used for |
|---|---|---|
| `0x435570` | **hero → agent** | presentation only: the fade of an agent's sprites (`0x4496F0`, alpha `+0x274` steps of 10 between 0 and 100, sprite flags via `0x547B40`) and whether a click on an agent counts (`0x4A5760`) |
| `0x435410` | agent → agent | AI: whether one NPC sees another (nine callers in `agents`) |
| `0x4356F0` | agent → all agents | AI: an agent's list of up to 16 seen agents, with "now sees"/"lost sight" story events (`0x50C880`/`0x50CF60`); called from the agent manager update |

The fade function (`0x4496F0`) re-runs the test only when the hero's or the agent's tile changes; outside the range the agent fades out over ten frames, inside it fades in.

**Global switch:** settings object (`0x65B3D0`, `config-files.md`) field `+0x2C`. The constructor sets it to 1, and no config key writes it (`line of sight on/off` is parsed but ignored in 1.0062A). With 0 the fade and click code skips the test – every agent on screen stays visible.

## Measured values (DE `dd-test`, 2560×1440, memory read while the game ran)

| Who | Current sight (= base) |
|---|---|
| New game, Survivor m/f, Warrior m, Wizard m/f | 12 |
| New game, Warrior f | 14 (12 + Elven Sight step 1, which she starts with) |
| Hero in test save `T-draussen` (Warrior f) | 14 |
| … after Elven Sight steps 2, 3, 4, 5 | 18, 26, 36, **48** |
| … after Ranger sight steps 1, 2, 3 | 15, 16, 17 |
| NPCs around `T-draussen` | 8, 12 or 14 |

Agent table walked from `0x658D50`; the hero is the agent with vtable `0x6098CC` (`CPartyMember`). The skills were learned through the skill window after giving the hero free skill points (skill manager `0x7467FC` `+0x20`) and level 20 (stats `+0x1C`/`+0x50`) in memory, without saving. The female warrior's start with Elven Sight is inferred: after four learned steps the tooltip shows the maximum step 5. Elven Sight adds 2 + 4 + 8 + 10 + 12 = 36 tiles in all, Ranger sight 1 per step; the window refused Ranger sight's 4th step (greyed out, reason not checked). 14 tiles are 448 px – matches the ≈450 px vanishing point seen at 1920×1080.

## Clicks on persons and talking

Checked in Ghidra 12.2 (1.0062A), 2026-11-01.

- **The agent click handler `0x4A5760`** (`__thiscall` on the player; clicked agent id at player `+0x458`, the selection at `+0x4B4` gives the hero) is called by the click `0x4A81D0` and the button press handler `0x4A6360`. In order: the sight test `0x435570` (only with the settings switch `+0x2C`, see above), a cursor mode for items (`0x658C38 +0x10`), then the alignment check `0x4380A0`. **Hostile:** attack. **Friendly person** (id below the table's `+0x14`, no flag `0x38` in the selection entry, hero `+0x610` = 0): `0x429C20` turns the hero toward it, and if the person's `+0x1B0` is -1 the handler calls **`0x50DA50(hero id, person id)`** (`__cdecl`, its only caller): it queues story event `0x1500014` with both ids for Osiris, whose scripts open the dialog (greetings, trade and story dialogs all start there). Other branches (party members, followers) do not reach `0x50DA50`.
- **The hero never walks there:** the handler starts no move, so in the original the dialog opened at any distance within the sight – about 12 tiles, half an 800×600 screen. With `[Sight] Range=screen` and `Clicks=follow` that becomes the whole screen.
- **Click move `0x5173E0`** (`__thiscall` on the selection, world x, world y): for every selected party member it sets running from the always-run getter `0x4A6FA0` and starts the pathfinding move (agent vtable `+0x08`, target tile). The click finds a free spot first with **`0x56F110`** (`__thiscall` on the map `0x74ECA0`; x in/out, y in/out, 3, reference x, reference y, 2 – the hero's position as reference).
- **The player's frame `0x4A8A50`** (`__thiscall` on the player) runs every frame and dispatches presses and clicks (`0x4A6360`, `0x4A8320`, `0x4A81D0`).
- The mod's `[Sight] TalkDistance` holds `0x50DA50` back and moves the hero with these calls (`src/features/talk.h`).

## What it means for the mod

- The range was evidently made for the original screens: a sight of 12–14 tiles (384–448 px) covers about half the width of an 800×600 screen (400 px) and falls short of 1024×768 (512 px). A hero with full Elven Sight (48 tiles = 1536 px) saw and could click far beyond the edge of any original screen. At 1920×1080 or 2560×1440 much of the visible world lies outside the range, so persons there are not drawn.
- **The mod's fix (`src/features/sight.cpp`):** a detour on `0x435570` (only two callers, both presentation) raises the hero's current sight by the screen's half width beyond 800×600 in tiles plus a 2-tile margin (without it persons faded shortly before the edge, T1.44-W) for the call and puts it back – AI perception (`0x435410`, `0x4356F0`) stays untouched, so fights and story events do not change; the line-of-sight check stays. The screen width comes from the game's global (loaded at the start of the walk circle check, `movement.md`). In game it ran dozens of times per second while agents moved, so the detour does no more than set and restore one field.
- **Sight bonuses are part of the hero's range:** Elven Sight and "+sight" items raise the same `+0x20` the presentation test reads, so any change to the range changes what they are worth. And the same test decides whether a **click on an agent counts** (`0x4A5760`) – a larger range lets the hero target enemies farther away, a gameplay effect (ranged combat), not only a visual one. Variants: (a) multiply the whole range by the screen factor – the bonus keeps its share, its absolute gain grows; (b) add the difference between the screen's half size and 800×600's to the range – every bonus keeps its absolute size in tiles; (c) only raise the range to the screen edge (`max`) – bonuses stop mattering until they exceed the screen; (d) scale only for the fade, not for clicks – persons stay visible but cannot be clicked beyond the original range.
- **Simplest switch:** settings `+0x2C` = 0 shows every agent on screen, through walls too – a bigger change to the game's feel; at most an option.
- Ranged attack range, enemy perception and the mod's combat ranges: [combat-sight.md](combat-sight.md). The minimap and the shroud reveal use the hero's sight in their own code: [minimap-shroud.md](minimap-shroud.md).
