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

// Hooks the light call at `heroLight`; `screenHeight` points to the game's screen height (read on
// every call). hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallLightCircleAt(void* heroLight, const int* screenHeight);

// Applies [Sight] LightCircle; call after hooks::Init and game::IdentifyExe.
bool InstallLightCircle();

}  // namespace ddmod::features
