#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: after a teleport the game could crash because it still held the number of the creature under the cursor
// although that creature had been removed (docs/re/engine-bugs.md). Now removing it also ends the highlight.

// Frees one creature or person (__thiscall on the agent table; number; returns nothing). Every removal goes
// through it, that before a load as well.
inline constexpr std::string_view kFreeAgentPattern =
    "53 8B 5C 24 08 56 8B F1 8B 46 0C 83 3C 98 00 57 8D 3C 98 0F 84 90 00 00 00 8B 07 8B 88 7C 02 00 00";
inline constexpr std::uint32_t kFreeAgentRva = 0x225D0;

// One of the places that use the highlight without a check (in the player's frame function). It reads the number
// under the cursor and resets it to -1, so the variable's address stands there twice.
inline constexpr std::string_view kHighlightUsePattern =
    "A1 ?? ?? ?? ?? 3B C7 74 2C 8B 0D ?? ?? ?? ?? 8B 51 0C 8B 04 82 80 B8 18 02 00 00 01 75 11 8B 80 E4 02 00 00 85 C0 "
    "74 07 8B C8 E8 ?? ?? ?? ?? 89 3D ?? ?? ?? ?? 83 BE 7C 04 00 00 02";
inline constexpr std::uint32_t kHighlightUseRva = 0xA8AE0;
inline constexpr std::size_t kHighlightReadOperand = 1;
inline constexpr std::size_t kHighlightClearOperand = 49;

inline constexpr int kNoHighlight = -1;

// The variable that `use` (code matching kHighlightUsePattern) reads and resets; nullptr if the two differ.
int* HighlightOf(const std::uint8_t* use);

// Hooks `freeAgent`. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallHighlightCrashFixAt(void* freeAgent, int* highlight);

// Applies [Fixes] HighlightCrash (1 = on, default).
bool InstallHighlightCrashFix();

}  // namespace ddmod::features
