#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ddmod::features {

// Fix: Timmy's scene at the thieves' house starts on the hill beside it (docs/re/regions.md). The
// region that starts it has two corners up on the hill, where a hero passing by sets it off. The game
// reads the regions of the story from region.000 of its installation at every start; the mod has it
// read a temporary copy without these two corners. The file itself is never changed.

enum class RegionState {
    Unreadable,
    Unknown,  // not as expected: left alone (patch 1.34 has a region of its own here)
    Fixed,
};
struct RegionResult {
    RegionState state = RegionState::Unreadable;
    std::vector<std::uint8_t> data;  // the corrected file, empty unless Fixed
};

// Corrects region.000 in memory.
RegionResult FixRegions(std::span<const std::uint8_t> data);

// Reads a file of regions (__thiscall on the regions; path).
inline constexpr std::string_view kReadRegionsPattern =
    "53 8B 5C 24 08 56 57 68 ?? ?? ?? ?? 53 8B F9 E8 ?? ?? ?? ?? 8B F0 83 C4 08 85 F6 75 14 53 68 ?? ?? ?? ?? E8 ?? "
    "?? ?? ?? 83 C4 08 5F 5E 5B C2 04 00 56 8B CF E8 ?? ?? ?? ?? 56 E8";
inline constexpr std::uint32_t kReadRegionsRva = 0x18ED80;

// Hooks the function. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallRegionFixAt(void* readRegions);

// Applies [Fixes] RegionTimmy (1 = on, default).
bool InstallRegionFix();

}  // namespace ddmod::features
