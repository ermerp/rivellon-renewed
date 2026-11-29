#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Persons on the minimap (docs/re/minimap-shroud.md). The minimap marks every agent within the
// hero's sight (the larger of two stats values, × 32 world units; no line of sight test), the
// sight the game uses for fading persons in and out. [Sight] Range=screen raises the sight only
// while the game asks "does the hero see this agent", so the minimap kept the original range and
// lost persons that are drawn on screen. [Sight] Minimap=screen raises the hero's sight by the same
// tiles (ExtraSightTiles) for the duration of the minimap's marker pass.

// The marker pass (__thiscall on the minimap; target surface, x, y, depth counter pointer): from
// its start up to the call of the party getter, which it uses to get the hero (party member 0).
inline constexpr std::string_view kMinimapAgentsPattern =
    "83 EC 18 55 8B E9 83 C8 FF 89 6C 24 04 39 45 18 0F 84 ?? ?? ?? ?? 39 45 1C 0F 84 ?? ?? ?? ?? 39 45 20 0F 84 ?? "
    "?? ?? ?? A1 ?? ?? ?? ?? 8B 88 B4 04 00 00 56 6A 00 E8 ?? ?? ?? ?? 8B 48 2C 8B 51";
// RVA of the match in the verified 1.0062A build (fallback only, rule 8).
inline constexpr std::uint32_t kMinimapAgentsRva = 0x4E1B0;
// The player object's global (operand), and the party getter's call (rel32 operand; the call ends
// 4 bytes later). The getter is __thiscall on the player's party list (+0x4B4), argument index.
inline constexpr std::size_t kMinimapPlayerOperandOffset = 0x29;
inline constexpr std::size_t kMinimapPartyGetterCallOffset = 0x37;
inline constexpr std::size_t kPlayerPartyField = 0x4B4;
// The pass draws markers only while all three marker images of the minimap (+0x18, +0x1C, +0x20)
// are loaded (not -1); the detour asks the same before it gets the hero.
inline constexpr std::size_t kMinimapMarkerFields[] = {0x18, 0x1C, 0x20};

enum class SightMinimap { Screen, Original };

// [Sight] Minimap: screen (default) or original. Invalid text gives the default and `valid` = false.
SightMinimap ParseSightMinimap(std::string_view text, bool& valid);

// Hooks the marker pass at `minimapAgents`; `player` points to the game's player global,
// `partyGetter` is the party getter, `screenWidth` points to the game's screen width.
// hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallMinimapAt(void* minimapAgents, void* const* player, void* partyGetter, const int* screenWidth);

// Applies [Sight] Minimap (only with [Sight] Range=screen); call after hooks::Init and
// game::IdentifyExe.
bool InstallMinimap();

}  // namespace ddmod::features
