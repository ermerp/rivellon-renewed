#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ddmod::features {

// Fix: crash in Verdistis with games from patch 1.34 (docs/re/move-scripts.md). In the data the move
// scripts of two guards ("Verdistis Patrol1", "Verdistis Patrol4") jump to word 6, the middle of a
// command. 1.0062A corrects these jumps to word 9 after it has read the two, but not a guard who
// stands at word 6 already, as in saves of 1.34. It then takes a parameter for a command and reads
// far outside the script. The mod sets such a guard to word 9 too, right after the game's correction.

// The game's correction (__thiscall on the agent, no arguments), from its start to the first name
// comparison. The Russian 1.0061 gets the agent in another register and does not match.
inline constexpr std::string_view kPatrolRepairPattern =
    "56 8B F1 B8 F0 01 00 00 57 66 39 86 14 02 00 00 0F 85 CA 00 00 00 8B 8E 1C 02 00 00 68 ?? ?? ?? ?? 51 E8 ?? ?? "
    "?? ?? 83 C4 08 85 C0 0F 85 AE 00 00 00 0F B7 86 BA 02 00 00";
inline constexpr std::uint32_t kPatrolRepairRva = 0x2F8F0;

inline constexpr std::size_t kAgentNumber = 0x214;         // 16 bits
inline constexpr std::size_t kAgentName = 0x21C;           // char*
inline constexpr std::size_t kAgentScript = 0x2B4;         // 16-bit words
inline constexpr std::size_t kAgentScriptCount = 0x2B8;    // 16 bits, words
inline constexpr std::size_t kAgentScriptPosition = 0x2BA; // 16 bits
inline constexpr std::size_t kAgentScriptRestart = 0x2BC;  // 16 bits, position after the script's end

// Where a guard with this script, corrected by the game, has to stand: `position` itself, or 9 (the
// place where he waits) if that is in the middle of a command. Any other script: `position`.
int PatrolPosition(std::span<const std::int16_t> script, int position);

// Corrects the agent if it is one of the two guards; true if something was changed.
bool RepairPatrol(void* agent);

// Hooks the game's correction. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallPatrolFixAt(void* repair);

// Applies [Fixes] VerdistisPatrol (1 = on, default).
bool InstallPatrolFix();

}  // namespace ddmod::features
