#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "features/skilltables.h"

namespace ddmod::features {

// Fix: the hero's own summoned creatures attack him while he is a ghost or in the body of a dead enemy
// (docs/re/summons.md). The change of shape gives him the side of the new shape, but his creatures stay on his
// old side, for which the new one is an enemy.
// The mod changes no side: while he is in another shape, the game's test for enemies answers "no" for these two
// sides. Nothing of it is saved.

// The hero in another shape.
inline constexpr std::size_t kHeroShape = 0x610;         // 0 = his own
inline constexpr std::size_t kHeroOwnAlignment = 0x42C;  // his own side, valid only in another shape

// The start of a fight or a blow: makes enemies of two sides that are none yet, for good (__thiscall on the
// agent table; attacker, target).
inline constexpr std::string_view kAttackPattern =
    "8B 41 0C 8B 4C 24 04 8B 54 24 08 55 8B 2C 88 56 8B 34 90 85 ED 0F 84 ?? ?? ?? ?? 85 F6 0F 84 ?? ?? ?? ?? F6 86 20 "
    "02 00 00 10 0F 85 ?? ?? ?? ?? 53 8B 5E 30 57 8B 7D 30 53 57 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0";
inline constexpr std::uint32_t kAttackRva = 0x23710;
inline constexpr std::size_t kAttackEnemyCall = 0x3F;  // its call of the enemy test, 5 bytes

// Hooks the test for enemies. `attackReturn`: where the call in the attack returns to; it gets the game's own
// answer. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallDisguiseAt(void* enemyTest, void* const* agents, std::uintptr_t attackReturn);

// Applies [Fixes] SummonsInDisguise (1 = on, default).
void InstallDisguise();

}  // namespace ddmod::features
