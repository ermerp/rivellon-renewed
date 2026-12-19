#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: skills from worn items raise the hero's base stats on every save and load
// (docs/re/engine-bugs.md). Elven Sight, Ranger sight and Antimagic write their bonus into the
// base sight and base resistances. The save keeps those values as they are, but near the end of
// loading the game puts every worn item on again, which grants the skills - and the bonus - once
// more. The saved values are right (a worn, usable item has its bonus in them, any other has not),
// so the mod puts them back after the items are on.
// Second part: an item the game refuses to put on again while loading (durability 0, or its
// requirements are met only with the bonus of an item that comes later) is entered into its slot
// all the same, with the mark "skills applied". The last recompute then lowers a skill that was
// never granted, or never grants one that is missing. The mod marks such a slot "not applied",
// as it is after putting an item on, and has the skills granted before it puts the values back.

// Puts the worn items of every agent on again (__thiscall on the agent table), called once, near
// the end of loading.
inline constexpr std::string_view kReequipPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 0C 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 20 64 A3 00 00 "
    "00 00 89 4C 24 18 33 C0 39 41 14 89 44 24 1C 0F 8E ?? ?? ?? ?? 8B 51 0C 8B 34 82 85 F6 0F 84 ?? ?? ?? ?? 83 CF "
    "FF 39 BE 40 02 00 00";
inline constexpr std::uint32_t kReequipRva = 0x22BC0;
// Fills the hero's item slots from his equipment (__thiscall on the equipment object).
inline constexpr std::string_view kFillSlotsPattern =
    "8B 15 ?? ?? ?? ?? 8B 41 0C 8B 52 0C 8B 04 82 F6 80 20 02 00 00 40 0F 84 ?? ?? ?? ?? 53 55 56 8B 70 2C 33 C0 89 "
    "86 F0 00 00 00";
inline constexpr std::uint32_t kFillSlotsRva = 0x1C610;

// The hero is the first agent of the table (the loading code takes him from there).
inline constexpr std::size_t kAgentEquipmentField = 0x23C;
// Stats object: base sight, the four base resistances, per slot "skills not applied" and the item.
inline constexpr std::size_t kBaseSightField = 0x54;
inline constexpr std::size_t kBaseResistancesField = 0x5C;
inline constexpr std::size_t kSlotNotAppliedField = 0xC4;
inline constexpr std::size_t kSlotItemField = 0xF0;
inline constexpr std::size_t kItemSlots = 11;
// Virtual method that recomputes the stats and grants or takes away the items' skills.
inline constexpr std::size_t kRecomputeSlot = 1;

// Base sight and the four base resistances.
using BaseStats = std::array<int, 5>;
BaseStats ReadBaseStats(const void* stats);
void WriteBaseStats(void* stats, const BaseStats& values);

// Hooks both functions. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallItemSkillFixAt(void* reequip, void* fillSlots);

// Applies [Fixes] ItemSkills (1 = on, default).
bool InstallItemSkillFix();

}  // namespace ddmod::features
