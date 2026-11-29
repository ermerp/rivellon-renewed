#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// The hero's light circle at today's resolutions (docs/re/lighting.md). Inside, and outside in the
// evening and at night, the game lights a disc around the hero whose radii are constants in its
// code (inside 180/220 px, outside 220/320 px) - sized for 800x600, so at 2560x1440 it covers 40 %
// of the share of the screen it was made for. The game multiplies both radii by a fade percentage
// (0-100) of the hero's sprite object on every call; [Sight] LightCircle=screen raises that
// percentage by screen height / 600 for the duration of the call, so the circle keeps its share of
// the screen's height and still fades in and out as in the game.

// The light call (__thiscall on the hero's sprite object; camera x, camera y, inside flag), up to
// the load of the game's screen height (operand at kHeroLightHeightOperandOffset).
inline constexpr std::string_view kHeroLightPattern =
    "83 EC 0C 56 8B F1 8B 86 3C 02 00 00 66 83 B8 14 02 00 00 78 74 10 F7 80 24 02 00 00 00 01 00 10 0F 85 ?? ?? "
    "?? ?? 83 BE 8C 02 00 00 00 0F 84 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 53 E8 ?? ?? ?? ?? 8B 5C 24 20 85 DB 75 14 83 "
    "C0 F7 83 F8 0A 77 0C 39 1D ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? A1 ?? ?? ?? ?? 99 2B C2 D1 F8 03 44 24 18 57 89 44 "
    "24 0C A1 ?? ?? ?? ??";
// RVA of the match in the verified 1.0062A build (fallback only, rule 8).
inline constexpr std::uint32_t kHeroLightRva = 0x48250;
inline constexpr std::size_t kHeroLightHeightOperandOffset = 0x6F;

// Fade percentage of the light in the sprite object.
inline constexpr std::size_t kHeroLightPercentField = 0x264;

inline constexpr int kOriginalScreenHeight = 600;

enum class LightCircle { Screen, Original };

// [Sight] LightCircle: screen (default) or original. Invalid text gives the default and `valid` = false.
LightCircle ParseLightCircle(std::string_view text, bool& valid);

// Percent the circle is drawn at for a screen `screenHeight` pixels tall: height / 600, rounded;
// never below 100.
int LightCirclePercent(int screenHeight);

// Ranger sight (F82): the skill adds one tile of sight per step, almost nothing against today's
// larger sight, so with [Sight] RangerSight=skill each step also widens the light circle by 1/14
// (+36 % at step 5) - the share one tile of sight adds to the shroud's reveal at the hero's usual
// sight 14, so the circle's edge and the reveal's edge grow together (chosen by the human in
// T1.55-W over +5 % per step).
enum class RangerSight { Skill, Original };
inline constexpr int kRangerLightSightTiles = 14;
inline constexpr const char* kRangerSightSkill = "Rangersight";

// [Sight] RangerSight: skill (default) or original. Invalid text gives the default and `valid` = false.
RangerSight ParseRangerSight(std::string_view text, bool& valid);
// Percent the circle is drawn at: `screenPercent` (LightCirclePercent, or 100 with
// LightCircle=original) widened by Ranger sight `step` (0-5; 0 = as without the skill), rounded.
int HeroLightPercent(int screenPercent, int step);
// The light circle's growth in percent at Ranger sight `step` (1-5), as the skill text shows it:
// 7 per step (7, 14 ... 35). The circle grows by 7.14 % per step; rounding that sum would read
// 21, 29 (a step of 8) - the human chose the even steps, the difference cannot be seen.
int RangerLightBonus(int step);

// Hooks the light call at `heroLight`; `screenHeight` points to the game's screen height (read on
// every call), or is null for LightCircle=original. `skillByName` and `skillManager` (sight.h) find
// the player's Ranger sight; null = the skill does not widen the circle. hooks::Init must have
// succeeded. Exposed for the unit tests.
bool InstallLightCircleAt(void* heroLight, const int* screenHeight, void* skillByName = nullptr,
                          void* const* skillManager = nullptr);

// Applies [Sight] LightCircle and RangerSight; call after hooks::Init and game::IdentifyExe.
bool InstallLightCircle();

// Floor tiles inside at today's resolutions (docs/re/lighting.md). The world's dungeons lie below
// y 0x8000; when the game draws the floor it counts a tile as inside (lit by the hero's inside
// light) if the tile is marked so or if the screen's top edge lies at y 0x8000 or below. The top
// edge moves away from the hero with the screen height: at 1440 lines it is 720 px above him, and
// near a dungeon's north wall it reaches above 0x8000 - the floor turns "outside", the hero's light
// circle goes out and the outside ambient light tints the floor. [Sight] InsideFloor=screen lowers
// the compared y by the half height beyond 600 lines, so the test sees the top edge of an 800x600
// screen around the same center, as in the original.

// The floor draw (__thiscall on the map view; camera x, camera y): hooked to keep the threshold
// in step with the screen height.
inline constexpr std::string_view kFloorDrawPattern =
    "83 EC 34 53 55 56 57 8B E9 89 6C 24 38 D9 05 ?? ?? ?? ?? 8B 5C 24 4C D9 5C 24 10 8B 7C 24 48 8B C7 99 83 "
    "E2 3F 03 C2 8B";
inline constexpr std::uint32_t kFloorDrawRva = 0x19D9D0;
// The inside test in the floor draw: top edge (EDX) against 0x8000, then the load of the screen
// height.
inline constexpr std::string_view kFloorInsidePattern =
    "A1 ?? ?? ?? ?? 33 C9 89 4C 24 30 3B C1 75 15 8B 55 40 03 D3 81 FA 00 80 00 00 7C 08 C7 44 24 30 01 00 "
    "00 00 3B C1 A1 ?? ?? ?? ??";
inline constexpr std::uint32_t kFloorInsideRva = 0x19DAF0;
inline constexpr std::size_t kFloorInsideThresholdOffset = 0x16;
inline constexpr std::size_t kFloorInsideHeightOperandOffset = 0x27;
inline constexpr int kFloorInsideOriginalThreshold = 0x8000;

enum class InsideFloor { Screen, Original };

// [Sight] InsideFloor: screen (default) or original. Invalid text gives the default and `valid` = false.
InsideFloor ParseInsideFloor(std::string_view text, bool& valid);

// The y the top edge is compared against for a screen `screenHeight` pixels tall:
// 0x8000 - (height / 2 - 300); 0x8000 at 600 lines and less.
int InsideFloorThreshold(int screenHeight);

// Hooks the floor draw at `floorDraw`; before each call it writes the threshold for the height at
// `screenHeight` into the 4-byte immediate at `threshold` when it changed. hooks::Init must have
// succeeded. Exposed for the unit tests.
bool InstallInsideFloorAt(void* floorDraw, std::uintptr_t threshold, const int* screenHeight);

// Applies [Sight] InsideFloor; call after hooks::Init and game::IdentifyExe.
bool InstallInsideFloor();

}  // namespace ddmod::features
