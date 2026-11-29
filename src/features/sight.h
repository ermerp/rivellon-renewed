#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Hero's sight at today's resolutions (docs/re/visibility.md). The game hides persons and
// monsters farther from the hero than his sight (stats +0x20, in tiles of 32 px): 12-14 tiles at
// the start, enough for the 800x600 screens it was made for; at 2560x1440 people vanish in the
// middle of the screen. [Sight] Range=screen adds the screen's half width beyond 800x600's to the
// sight while the game tests "does the hero see this agent", so every sight bonus (Elven Sight,
// Ranger sight, items) keeps its size in tiles. The test serves only the fading of agents and
// clicks on them; what NPCs and monsters see are different functions, adjusted only by
// [Sight] Combat (below) and never for story events.
// [Sight] Clicks=original keeps clicks on agents at the original sight (the click handler is
// hooked to tell its calls apart).

// The hero -> agent test: __thiscall on an object whose +0xD4 is the hero agent, one argument
// (the agent id), returns 1 if the hero sees the agent.
inline constexpr std::string_view kHeroSeesAgentPattern =
    "51 A1 ?? ?? ?? ?? 8B 50 0C 8B 44 24 08 56 8B 34 82 85 F6 0F 84 ?? ?? ?? ?? 8B 91 D4 00 00 00 8B 86 84 02 "
    "00 00 3B 82 84 02 00 00";
// RVA of the match in the verified 1.0062A build (fallback only, rule 8).
inline constexpr std::uint32_t kHeroSeesAgentRva = 0x35570;

// The player's handler for a click on an agent (__thiscall, no arguments), the test's only other
// caller besides the fading.
inline constexpr std::string_view kAgentClickPattern =
    "A1 ?? ?? ?? ?? 8B 40 0C 53 8B D9 8B 8B 58 04 00 00 55 56 8B 34 88 8B 8B B4 04 00 00 8B 51 14";
inline constexpr std::uint32_t kAgentClickRva = 0xA5760;

// Start of the walk circle check (features/movement.h), which loads the game's screen width from
// its global (operand at +1); only the part before the walk radius patch, so it matches either way.
inline constexpr std::string_view kScreenWidthPattern =
    "A1 ?? ?? ?? ?? 8B 8E 1C 05 00 00 8B 1D ?? ?? ?? ?? 8B BE 20 05 00 00 99 2B C2 D1 F8 2B C8";
inline constexpr std::uint32_t kScreenWidthRva = 0xA65AE;
inline constexpr std::size_t kScreenWidthOperandOffset = 1;

// Hero agent in the test's object, stats object in the agent, current sight in the stats.
inline constexpr std::size_t kViewerHeroField = 0xD4;
inline constexpr std::size_t kAgentStatsField = 0x2C;
inline constexpr std::size_t kStatsSightField = 0x20;

// [Sight] Combat (docs/re/visibility.md, "Ranged attacks and enemy perception"): the game's
// "sees as an enemy" test (same layout as the hero -> agent test, any observer) and the four fight
// controller methods (__thiscall, no arguments; attacker agent at +0x04, target record at +0x08
// with the target agent at its +0x08), which fire a ranged attack only within the attacker's sight.
inline constexpr std::string_view kSeesEnemyPattern =
    "51 A1 ?? ?? ?? ?? 8B 50 0C 8B 44 24 08 53 56 8B 34 82 85 F6 0F 84 3A 01 00 00 8B 99";
inline constexpr std::uint32_t kSeesEnemyRva = 0x35410;
inline constexpr std::string_view kFightPatterns[] = {
    "56 8B F1 E8 ?? ?? ?? ?? 85 C0 75 1D 8B 46 08 83 78 1C 00 74 29 8B C8 8B 11 8B 42 08",
    "51 56 8B F1 E8 ?? ?? ?? ?? 85 C0 74 05 33 C0 5E 59 C3 8B 46 08 8B 40 08 8B 50 20 03",
    "56 8B F1 E8 ?? ?? ?? ?? 85 C0 74 04 33 C0 5E C3 8B 46 04 8B 88 58 02 00 00 53 33 DB",
    "83 EC 24 56 8B F1 E8 ?? ?? ?? ?? 85 C0 75 33 8B 46 04 80 B8 18 02 00 00 01 74 2E 8B",
};
inline constexpr std::uint32_t kFightRvas[] = {0x43E80, 0x44050, 0x44230, 0x44480};
// An agent's perception scan (__thiscall, no arguments, same object as the tests): which agents it
// notices - the list monsters pick their targets from, and the source of "now sees" story events -
// and the game's distance (__cdecl x1, y1, x2, y2), which the scan calls per agent.
inline constexpr std::string_view kPerceptionScanPattern =
    "83 EC 64 53 56 57 8B F9 8B B7 D4 00 00 00 B9 ?? ?? ?? ?? 89 7C 24 0C E8 ?? ?? ?? ??";
inline constexpr std::uint32_t kPerceptionScanRva = 0x356F0;
inline constexpr std::string_view kDistancePattern =
    "55 8B EC 51 53 8B 5D 08 8B 45 10 8B 55 0C 8B 4D 14 2B D8 79 03 F7 D3 43 2B D1 79 03";
inline constexpr std::uint32_t kDistanceRva = 0xECB0;
// Agent position: x = +0x04 + +0x1C, y = +0x08 + +0x20 (world units).
inline constexpr std::size_t kAgentX = 0x04, kAgentDx = 0x1C, kAgentY = 0x08, kAgentDy = 0x20;
inline constexpr std::size_t kFightAttackerField = 0x04;
inline constexpr std::size_t kFightTargetRecordField = 0x08;
inline constexpr std::size_t kTargetRecordAgentField = 0x08;
// The agent's id, the argument the game passes to the "sees" tests.
inline constexpr std::size_t kAgentIdField = 0x214;

// Arrows (docs/re/visibility.md, "Arrow flight"): the scheduled shot (__cdecl attacker, shot
// record; the target's index in the agent table at record +0x10) builds the arrow from where both
// stand and calls, through the arrow type's spawner, the path setup (__cdecl start a, h, c, end
// a, h, c, path out, lifetime out, speed). An arrow flies straight at `speed` per tick in path
// space (a = x + y, c = -2y, h = height) for 1024 / speed ticks whatever the distance, and hits the
// first enemy in its way - so it falls short beyond about 32 tiles across and 14 down the screen,
// and it flies to where the target stood. The agent table pointer is the operand at +0x3D.
inline constexpr std::string_view kShotPattern =
    "83 EC 5C 56 8B 74 24 64 8B 86 54 02 00 00 89 44 24 1C 85 C0 75 12 8B 44 24 68 50 E8 ?? ?? ?? ?? 83 C4 04 5E "
    "83 C4 5C C3 8B 4C 24 68 8B 41 10 83 CA FF 3B C2 0F 84 ?? ?? ?? ?? 57 8B 3D ?? ?? ?? ?? 8B 7F 0C 8B 3C 87";
inline constexpr std::uint32_t kShotRva = 0x15740;
inline constexpr std::size_t kShotAgentTableOperandOffset = 0x3D;
// The skill lookup `0x541C00` (__thiscall on the skill manager, skill name): finds the name in the
// game's skill name table and returns the manager's skill object with that id, or 0. The skill
// manager pointer `0x7467FC` is the operand at +5 of `0x5417E0` (docs/re/skills.md, "Elven Sight
// level"). A skill object holds "learned" at +0x34 and its value at +0x20 (0, 20, ... up to 99).
inline constexpr std::string_view kSkillByNamePattern =
    "53 55 8B 6C 24 0C 56 57 8B D9 BF 01 00 00 00 33 F6 8B 04 B5 ?? ?? ?? ?? 50 55 E8 ?? ?? ?? ?? 83 C4 08 85 C0 "
    "74 10 46 47 83 FE 60 7C E4";
inline constexpr std::uint32_t kSkillByNameRva = 0x141C00;
inline constexpr std::string_view kSkillManagerPattern = "8B 41 30 8B 15 ?? ?? ?? ?? 56 8D 04 80 57 8D 7C C2 38 8B 54 24 0C";
inline constexpr std::uint32_t kSkillManagerRva = 0x1417E0;
inline constexpr std::size_t kSkillManagerOperandOffset = 5;
inline constexpr std::size_t kSkillValueField = 0x20;
inline constexpr std::size_t kSkillLearnedField = 0x34;
inline constexpr std::size_t kSkillIdField = 0x30;
inline constexpr const char* kElvenSightSkill = "IncreasedRange";
inline constexpr int kSkillSteps = 5;
inline constexpr std::string_view kArrowPathPattern =
    "83 EC 34 8B 44 24 44 2B 44 24 38 56 8B 74 24 50 57 8B 7C 24 48 8B CE 2B CF 8B D1 0F AF D1 8B C8 0F AF C8 03 "
    "D1 89 54 24 4C 89 44 24 08 DB 44 24";
inline constexpr std::uint32_t kArrowPathRva = 0x164A80;
inline constexpr std::size_t kShotTargetField = 0x10;
// Agent table: agents by index at +0x0C, their count at +0x10.
inline constexpr std::size_t kAgentListField = 0x0C, kAgentCountField = 0x10;
// A walking agent adds this velocity (two floats, world units per tick) to its position each tick
// while its step counter is above 0.
inline constexpr std::size_t kAgentVelocityX = 0x22C, kAgentVelocityY = 0x230, kAgentMoveSteps = 0x278;
// Ticks an arrow flies on past its aim point, so it still passes through the target's cell.
inline constexpr int kArrowLifeMarginTicks = 2;

inline constexpr int kTileSize = 32;
inline constexpr int kOriginalScreenWidth = 800;
// Added beyond the half width: the test measures to an agent's position with a distance
// approximation that overestimates, so without it persons fade out shortly before the screen edge
// (T1.44-W).
inline constexpr int kEdgeMarginTiles = 2;

// The hero's sight at the start of a new game; the reference for scaling other agents' sight.
inline constexpr int kOriginalHeroSight = 12;

enum class SightRange { Screen, Original };
enum class SightClicks { Follow, Original };
enum class SightCombat { Screen, Original };
enum class SightAimLead { Extra, Full, Off, Skill };

// [Sight] Range: screen (default) or original; [Sight] Clicks: follow (default) or original.
// Invalid text gives the default and `valid` = false.
SightRange ParseSightRange(std::string_view text, bool& valid);
SightClicks ParseSightClicks(std::string_view text, bool& valid);
// [Sight] Combat: screen (default) or original.
SightCombat ParseSightCombat(std::string_view text, bool& valid);
// [Sight] AimLead: extra (default), full, off or skill.
SightAimLead ParseSightAimLead(std::string_view text, bool& valid);
// The next mode for the test hotkey [Keys] CycleAimLead: extra -> full -> off -> skill -> extra.
SightAimLead NextAimLead(SightAimLead mode);

// [Sight] ArrowSpeed: the hero's arrows' speed in percent of the game's,
// kMinArrowSpeed..kMaxArrowSpeed, or kArrowSpeedSkill ("skill"). The collision looks at the 2 x 2
// cells around an arrow each tick (docs/re/projectiles.md), so above twice the speed an arrow could
// skip a target. Invalid text gives 100 and `valid` = false; numbers outside the range are clamped.
inline constexpr int kMinArrowSpeed = 100;
inline constexpr int kMaxArrowSpeed = 200;
inline constexpr int kArrowSpeedStep = 50;
inline constexpr int kArrowSpeedSkill = 0;
int ParseArrowSpeed(std::string_view text, bool& valid);
// The next speed for the test hotkey [Keys] CycleArrowSpeed: 100 -> 150 -> 200 -> skill -> 100.
int NextArrowSpeed(int percent);

// Elven Sight step 0 (not learned) .. kSkillSteps from a skill object (`learned`, `value`).
int SkillStep(bool learned, int value);
// skill: the speed grows evenly from 100 % (step 0) to kMaxArrowSpeed (step 5).
int SkillArrowSpeed(int step);
// skill: extra's share (with the hero's sight without skills, kOriginalHeroSight) moved step / 5
// of the way to full.
float SkillLeadShare(int step, int distance);

// Ticks until an arrow flying `speed` per tick meets a target `da`, `dc` away in path space that
// moves `va`, `vc` per tick in a straight line; -1 if it never does (target as fast as the arrow).
float InterceptTicks(float da, float dc, float va, float vc, float speed);

// Share of the flight time an arrow leads its target by: extra = only the part beyond the
// attacker's original reach (`distance` and `originalReach` in world units), so a far shot misses
// a moving target as often as a shot at the original range did; full = all of it; off = none.
float LeadShare(SightAimLead mode, int distance, int originalReach);

// Tiles added to the hero's sight for a view `screenWidth` world units wide (= pixels while the
// game draws the world 1:1; a future zoom passes the visible world width): the half width beyond
// 800x600's, rounded up to whole tiles, plus kEdgeMarginTiles; 0 up to 800.
int ExtraSightTiles(int screenWidth);

// [Sight] Combat=screen: the sight an agent uses in "sees as an enemy" and the fight controllers.
// The hero as observer gets the same extra tiles as for seeing (his bow reaches what he sees; Elven
// Sight keeps its tiles); an agent watching the hero gets its sight scaled by
// (kOriginalHeroSight + extra) / kOriginalHeroSight, so the differences between monsters keep their
// proportion; everything else is unchanged.
int CombatSight(int sight, bool observerIsHero, bool targetIsHero, int extraTiles);

// Sneaking (docs/re/visibility.md): the Survivor's special move sets flag 0x20 in the agent flags,
// and the game cuts the range of anyone seeing such a target to a half by day, a quarter at night.
// The levels and story scenes were built around the original ranges, so Combat=screen leaves a
// sneaking hero alone: enemies see him with their own sight, as in the game (no switch of its own -
// the human, 2026-11-28: anything else would change the game's feel too much).
inline constexpr std::size_t kAgentFlagsField = 0x220;
inline constexpr std::uint32_t kAgentSneakFlag = 0x20;
// Whether Combat=screen scales an enemy's sight against the hero with agent flags `heroFlags`.
bool ScalesAgainstHero(std::uint32_t heroFlags);

// Hooks the test at `heroSeesAgent` and, if `clicks` is Original, the click handler at
// `agentClick`; `screenWidth` points to the game's screen width. hooks::Init must have succeeded.
// Exposed for the unit tests.
bool InstallSightAt(void* heroSeesAgent, void* agentClick, const int* screenWidth, SightClicks clicks);

// Hooks "sees as an enemy" at `seesEnemy` and the fight controller methods in `fight` (count
// `fightCount`) for [Sight] Combat=screen, and the perception scan with the distance it uses: while
// an agent scans, the hero's distance is shrunk by sight / CombatSight if the agent sees him as an
// enemy with the scaled sight (the game's own alignment and line-of-sight test), so enemies notice
// him as far as they would see him and friendly NPCs (greetings, story events) stay as they were.
// Needs InstallSightAt first (it learns the hero there). `perceptionScan`/`distance` may be null.
bool InstallCombatSightAt(void* seesEnemy, void* const* fight, std::size_t fightCount, void* perceptionScan,
                          void* distance);

// Hooks the scheduled shot at `shot` and the path setup at `arrowPath` for [Sight] Combat=screen:
// every shot's arrow lives long enough to reach its aim point; the hero's arrows also aim ahead of
// a walking target by LeadShare(`aimLead`) of the flight time and fly at `speedPercent` of the
// game's speed (skill: by his Elven Sight step, read through `skillByName` on the manager that
// `skillManager` points to; both may be null, then the step is 0). Other archers aim and fly as in
// the game. `agentTable` points to the game's global that holds the agent table. Uses the distance
// hooked by InstallCombatSightAt if there is one.
bool InstallArrowsAt(void* shot, void* arrowPath, void* const* agentTable, SightAimLead aimLead, int speedPercent,
                     void* skillByName = nullptr, void* const* skillManager = nullptr);

// The Wizard's special move "swap places" (docs/re/skills.md): its start method (__thiscall on the
// move object, the target's agent id; vtable 0x60936C slot 1) is called only by the right click on
// the agent under the cursor and tests neither sight nor distance - its reach is that of the drawn
// persons, so Range=screen makes it the whole screen. With Combat=original the mod gives it back
// the original reach: a target the game's own hero -> agent test (unraised) does not see is refused
// with the game's own line "I can't do that here" (text 0x5A of group 10000, as the game refuses the
// swap elsewhere). The pattern is the method's start; the operands below are read from it.
inline constexpr std::string_view kSwapStartPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 0C 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 20 64 A3 00 "
    "00 00 00 89 4C 24 1C 83 79 08 00 A1 ?? ?? ?? ?? 8B 40 0C 8B 51 04 8B 34 90 0F 85 ?? ?? ?? ?? F7 86 20 02 00 "
    "00 00 00 08 00 0F 85 ?? ?? ?? ?? 8B 4C 24 30 83 F9 FF 0F 84 ?? ?? ?? ?? 8B 56 2C 83 BA 8C 00 00 00 05 7F ?? "
    "83 BE E4 02 00 00 00 0F 84 ?? ?? ?? ?? 6A 47 68 10 27 00 00 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 50 8B 86 E4 02 00 "
    "00 50 E8";
inline constexpr std::uint32_t kSwapStartRva = 0x42C20;
inline constexpr std::size_t kSwapAgentTableOperandOffset = 0x30;  // the agent table global
inline constexpr std::size_t kSwapTextsOperandOffset = 0x81;       // the text table object
inline constexpr std::size_t kSwapTextCallOffset = 0x85;           // E8: text by group and id (__thiscall)
inline constexpr std::size_t kSwapSayCallOffset = 0x92;            // E8: speech bubble (__cdecl)
inline constexpr std::size_t kSwapMoveRunningField = 0x08;  // the move runs: the game ignores the click
inline constexpr std::size_t kSwapMoveAgentField = 0x04;    // index of the move's agent in the table
inline constexpr std::size_t kAgentViewerField = 0x258;     // the object the hero -> agent test runs on
inline constexpr std::size_t kAgentSpeechField = 0x2E4;     // the agent's speech bubble (0 = none)
inline constexpr int kTextGroupInterface = 10000;
inline constexpr int kTextCannotDoThatHere = 0x5A;

// Hooks the swap start at `swapStart` so the Wizard's swap keeps the original reach (above).
// `agentTable` points to the game's agent table global; `texts`, `textById` and `say` show the
// refusal (any may be null: then the refusal is silent). Needs InstallSightAt first.
bool InstallSwapReachAt(void* swapStart, void* const* agentTable, void* texts, void* textById, void* say);

// Applies [Sight]; call after hooks::Init and game::IdentifyExe.
bool InstallSight();

}  // namespace ddmod::features
