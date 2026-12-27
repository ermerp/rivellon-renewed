#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Frost of weapons and traps asks for the spirit resistance (docs/re/frost.md). The Freeze
// spell does nothing to an agent whose spirit resistance reaches the threshold of the spell's level;
// the frost effect of weapons and the freeze trap has a strength on the same scale, but never
// asks. Two rules to choose from, for the hero and for everybody else alike: the spell's (all or
// nothing), or a graded one. Both change the balance, so the default is neither.
//
// The graded rule: 1 % of spirit resistance makes the frost 1 % shorter, and for the time that was
// spared the target cannot be frozen again. Without that pause the next blow would freeze it at once,
// and the resistance would hardly be noticed. Nothing changes at 0 % and below; 100 % is immune.
// The pause needs no state of ours: the game starts no second frost while one runs, so the effect
// keeps its full length and only lets go of the target earlier.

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

// The frost effect's tick (__cdecl, the running effect): counts down, freezes, ends. 1 = over.
inline constexpr std::string_view kFrostTickPattern =
    "56 8B 74 24 08 57 8B 7E 0C 8B 47 3C 85 C0 75 08 5F B8 02 00 00 00 5E C3 8B 4E 4C 2B 4E 14 3B C1 75 2B 8B 06 F6 40 "
    "3C 04 74 23 8B 50 20 A1 ?? ?? ?? ?? 8B 48 0C 8B 04 91 85 C0 74 11 8B 80 5C 02 00 00 85 C0 74 07 8B C8 E8 ?? ?? ?? ?? "
    "8B 56 4C 2B 56 18 2B 56 14 39 57 3C 75 26 8B 46 08 F6 40 3C 04 74 1D";
inline constexpr std::uint32_t kFrostTickRva = 0xD0A20;

// Request of an effect.
inline constexpr std::size_t kRequestEffect = 0x04;
inline constexpr std::size_t kRequestTarget = 0x0C;
inline constexpr std::size_t kRequestFlags = 0x10;
inline constexpr std::size_t kRequestStrength = 0x14;  // 0-99
inline constexpr std::size_t kRequestTicksLeft = 0x3C;
inline constexpr int kFrostEffect = 30;
inline constexpr std::uint32_t kRequestTargetIsAgent = 8;
inline constexpr int kNoResistance = 99;  // the spell does not ask at this strength

// Running effect: its request and the lengths of its four parts in effect ticks (15 per second). The
// ice is drawn during the third one; a save keeps all of them.
inline constexpr std::size_t kEffectRequest = 0x0C;
inline constexpr std::size_t kEffectParts = 0x14;
inline constexpr std::size_t kEffectEnd = 0x38;  // its end function (__cdecl, the running effect)
inline constexpr int kEffectOver = 1;            // a tick's answer that makes the game call the end
// The frost's last part; also marks a frost that was not shortened. Its first part is 1 tick and its second 0:
// the other way round in a shortened frost that has let go, so that a save keeps that too.
inline constexpr int kFrostTail = 8;

inline constexpr int kFreezeLevels = 5;       // 20 points of strength each
inline constexpr std::size_t kAgentTable = 0x0C;  // agent manager: agents by number
inline constexpr std::size_t kAgentStats = 0x2C;
inline constexpr std::size_t kAgentFlags2 = 0x224;
inline constexpr std::uint32_t kAgentFrozen = 0x200;
inline constexpr std::size_t kStatsSpiritResistance = 0x34;  // with everything worn and learned

// Whether a target with this spirit resistance resists: the rule of the Freeze spell.
bool ResistsFrost(int spiritResistance, int strength, const int* thresholds);

enum class FrostRule { Spell = 1, Graded = 2 };  // values of the INI key

// Graded rule: for how many of `ticks` a target with this spirit resistance stays frozen; 0 = immune.
int FrozenTicks(int spiritResistance, int ticks);

// Hooks the start of effects. `agentManager` and `thresholds`: the game's pointer variables. hooks::Init
// must have succeeded. `frostTick`: only for the graded rule. Exposed for the unit tests.
bool InstallFrostResistanceAt(void* effectStart, void* const* agentManager, const int* const* thresholds,
                              FrostRule rule = FrostRule::Spell, void* frostTick = nullptr);

// Applies [Fixes] FrostResistance (1 = the spell's rule, 2 = graded; 0 = off, default).
bool InstallFrostResistance();

}  // namespace ddmod::features
