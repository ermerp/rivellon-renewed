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
// clicks on them; what NPCs and monsters see is a different function and stays as it was.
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

inline constexpr int kTileSize = 32;
inline constexpr int kOriginalScreenWidth = 800;
// Added beyond the half width: the test measures to an agent's position with a distance
// approximation that overestimates, so without it persons fade out shortly before the screen edge
// (T1.44-W).
inline constexpr int kEdgeMarginTiles = 2;

enum class SightRange { Screen, Original };
enum class SightClicks { Follow, Original };

// [Sight] Range: screen (default) or original; [Sight] Clicks: follow (default) or original.
// Invalid text gives the default and `valid` = false.
SightRange ParseSightRange(std::string_view text, bool& valid);
SightClicks ParseSightClicks(std::string_view text, bool& valid);

// Tiles added to the hero's sight on a screen `screenWidth` pixels wide: the half width beyond
// 800x600's, rounded up to whole tiles, plus kEdgeMarginTiles; 0 up to 800.
int ExtraSightTiles(int screenWidth);

// Hooks the test at `heroSeesAgent` and, if `clicks` is Original, the click handler at
// `agentClick`; `screenWidth` points to the game's screen width. hooks::Init must have succeeded.
// Exposed for the unit tests.
bool InstallSightAt(void* heroSeesAgent, void* agentClick, const int* screenWidth, SightClicks clicks);

// Applies [Sight]; call after hooks::Init and game::IdentifyExe.
bool InstallSight();

}  // namespace ddmod::features
