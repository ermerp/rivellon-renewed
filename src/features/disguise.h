#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "features/skilltables.h"

namespace ddmod::features {

// Fix: the hero's own summoned creatures attack him while he is a ghost or in the body of a dead enemy
// (docs/re/summons.md). The change of shape gives him the side of the new shape - so his enemies leave him
// alone -, but his creatures stay on his old side, for which the new one is an enemy.
// The mod lets them change sides with him, and back.

// The hero's change of shape (__thiscall on the hero; class, -1 = back to himself).
inline constexpr std::string_view kShapePattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 08 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 1C 64 A3 00 00 00 "
    "00 8B E9 8B 85 10 06 00 00 85";
inline constexpr std::uint32_t kShapeRva = 0x2BD10;
inline constexpr int kOwnShape = -1;

// Hooks the change of shape. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallDisguiseAt(void* shape, void* const* agents, const EnemyTest& enemies);

// Applies [Fixes] SummonsInDisguise (1 = on, default).
void InstallDisguise();

}  // namespace ddmod::features
