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

// [Sight] Range: screen (default) or original; [Sight] Clicks: follow (default) or original.
// Invalid text gives the default and `valid` = false.
SightRange ParseSightRange(std::string_view text, bool& valid);
SightClicks ParseSightClicks(std::string_view text, bool& valid);
// [Sight] Combat: screen (default) or original.
SightCombat ParseSightCombat(std::string_view text, bool& valid);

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

// Applies [Sight]; call after hooks::Init and game::IdentifyExe.
bool InstallSight();

}  // namespace ddmod::features
