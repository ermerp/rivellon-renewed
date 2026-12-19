#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: enemies that stay in the death pose and never become a corpse with loot
// (docs/re/engine-bugs.md, "Frost deaths"). An animation stands still while its agent is stunned: each
// step then adds the time since the step before to the time spent standing still. The game never
// sets the clock of "the step before" when an animation starts, so an agent stunned before the
// first step - a killing blow that also stuns - adds whatever the memory held. The animation then
// jumps past the one tick that makes the corpse, or waits for it far too long. The mod sets that
// clock when an animation starts; nothing changes for an animation whose first step is a normal one.

// Starts an animation (__thiscall on the animation; agent, pointer to the game clock).
inline constexpr std::string_view kAnimationStartPattern =
    "83 EC 24 53 56 57 8D 44 24 10 8B D9 50 89 5C 24 18 E8 ?? ?? ?? ?? 8B 4B 04 51 8D 54 24 1C 52 8D 44 24 24 50 8B "
    "CB E8 ?? ?? ?? ?? 8B C8 E8 ?? ?? ?? ?? 8B 44 24 34 8B 4C 24 38 89 4B 20 89 43 18";
inline constexpr std::uint32_t kAnimationStartRva = 0xE7A0;
// Animation object: clock of the last step.
inline constexpr std::size_t kAnimationLastStepField = 0x10;

// Hooks the function. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallDeathAnimationFixAt(void* animationStart);

// Applies [Fixes] DeathAnimation (1 = on, default).
bool InstallDeathAnimationFix();

}  // namespace ddmod::features
