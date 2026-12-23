#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Frost of weapons, arrows and traps asks for the spirit resistance (docs/re/frost.md). The Freeze
// spell does nothing to an agent whose spirit resistance reaches the threshold of the spell's level;
// the frost effect of weapons, arrows and the freeze trap has a strength on the same scale, but never
// asks. With the fix it follows the spell's rule, for the hero and for everybody else. Changes the
// balance, so it is off by default.

// Starts an effect (__thiscall on the effect manager; request). Returns the effect, or 0 if it does
// not start, which every caller expects.
inline constexpr std::string_view kEffectStartPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 28 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 3C 64 A3 00 00 "
    "00 00 8B E9 8B BD 84 01 00 00 3B BD 7C 01 00 00";
inline constexpr std::uint32_t kEffectStartRva = 0xDF5D0;

// The resistance check of the Freeze spell: it names the agent manager and the thresholds.
inline constexpr std::string_view kFreezeCheckPattern =
    "8B 0D ?? ?? ?? ?? 8B 40 20 8B 51 0C 8B 0C 82 3B CB 74 54 8B 57 14 83 FA 63 74 33 8B 2D ?? ?? ?? ?? B8 67 66 66 "
    "66 F7 EA C1 FA 03 8B C2 C1 E8 1F 03 C2 8B 51 2C 8B 52 34 3B 54 85 00 7C 10 5D 89 5F 3C 5F 89 5E 1C";
inline constexpr std::uint32_t kFreezeCheckRva = 0xD5F67;
inline constexpr std::size_t kFreezeAgentManagerOperand = 2;
inline constexpr std::size_t kFreezeThresholdsOperand = 29;

// Request of an effect.
inline constexpr std::size_t kRequestEffect = 0x04;
inline constexpr std::size_t kRequestTarget = 0x0C;
inline constexpr std::size_t kRequestFlags = 0x10;
inline constexpr std::size_t kRequestStrength = 0x14;  // 0-99
inline constexpr int kFrostEffect = 30;
inline constexpr std::uint32_t kRequestTargetIsAgent = 8;
inline constexpr int kNoResistance = 99;  // the spell does not ask at this strength

inline constexpr int kFreezeLevels = 5;       // 20 points of strength each
inline constexpr std::size_t kAgentTable = 0x0C;  // agent manager: agents by number
inline constexpr std::size_t kAgentStats = 0x2C;
inline constexpr std::size_t kStatsSpiritResistance = 0x34;  // with everything worn and learned

// Whether a target with this spirit resistance resists: the rule of the Freeze spell.
bool ResistsFrost(int spiritResistance, int strength, const int* thresholds);

// Hooks the start of effects. `agentManager` and `thresholds`: the game's pointer variables. hooks::Init
// must have succeeded. Exposed for the unit tests.
bool InstallFrostResistanceAt(void* effectStart, void* const* agentManager, const int* const* thresholds);

// Applies [Fixes] FrostResistance (1 = on; 0 = off, default).
bool InstallFrostResistance();

}  // namespace ddmod::features
