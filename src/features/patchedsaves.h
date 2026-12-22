#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: saving a game that goes back to a save of a patched game (1.33/1.34) crashes
// (docs/re/patch-134.md). When the game saves a generated item class, it looks for the bonus made for
// that class: the one whose first name is the class's own name. 1.34 also gives such classes the
// bonus of their weapon class, which has no names at all, and asking for its first name ends the game.
// A bonus without a name cannot be the class's own, so the mod lets the game pass over it, with the
// jump the game itself takes for others. It is not lost: the item part of the same record lists it.
// Both loops are changed alike, the one that counts the bonuses and the one that writes them.

// Each pattern: the game's own jump to the next bonus, then the check whether there is a first name
// with the call that ends the game.
inline constexpr std::string_view kCountOwnBonusPattern =
    "0F 84 A4 00 00 00 8B 8E 44 01 00 00 2B 8E 40 01 00 00 B8 AB AA AA 2A F7 E9 D1 FA 8B CA C1 E9 1F 03 CA 3B F9 72 "
    "05 E8 ?? ?? ?? ?? 8B 96 40 01 00 00 8B 3C 2A 8B 4F 68 2B 4F 64 83 C7 58 B8 93 24 49 92 F7 E9 03 D1 C1 FA 04 8B "
    "C2 C1 E8 1F 03 C2 75 05 E8 ?? ?? ?? ?? 83 7E 60 10";
inline constexpr std::uint32_t kCountOwnBonusRva = 0xB5383;
inline constexpr std::string_view kWriteOwnBonusPattern =
    "0F 84 21 01 00 00 8B 8E 44 01 00 00 2B 8E 40 01 00 00 B8 AB AA AA 2A F7 E9 D1 FA 8B CA C1 E9 1F 03 CA 3B E9 72 "
    "05 E8 ?? ?? ?? ?? 8B 96 40 01 00 00 8B 3C 17 8B 4F 68 2B 4F 64 83 C7 58 B8 93 24 49 92 F7 E9 03 D1 C1 FA 04 8B "
    "C2 C1 E8 1F 03 C2 75 05 E8 ?? ?? ?? ?? 83 7E 60 10";
inline constexpr std::uint32_t kWriteOwnBonusRva = 0xB54ED;
inline constexpr std::size_t kNoFirstNameCallOffset = 0x52;  // E8, the same in both

// Replaces the call at both places by a jump to where the game's own jump leads. False, with nothing
// changed, if the code there looks different. Exposed for the unit tests.
bool InstallPatchedSavesFixAt(std::uintptr_t countOwnBonus, std::uintptr_t writeOwnBonus);

// Applies [Fixes] PatchedSaves (1 = on, default).
bool InstallPatchedSavesFix();

}  // namespace ddmod::features
