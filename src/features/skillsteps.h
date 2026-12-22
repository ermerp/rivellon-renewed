#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ddmod::features {

// Fix: taking off an item with Elven Sight, Ranger sight or Antimagic does not take back what putting
// it on gave (docs/re/engine-bugs.md). The three skills write their bonus into the hero's base values.
// Going up, the entry of the step table for the new step is added. Going down, the sight skills
// subtract the entry of the step that is left, not of the one that is given up: Elven Sight's table is
// uneven, so every change of the bow leaves 2 tiles of sight behind. And a skill the hero has learned to
// the top himself keeps its value when the item goes; all three then subtract two entries for one.
// The mod lets the method run and sets the base values to "before, less the entry of the step given up".
// The skill's own values (level, learned points) stay as the game sets them.

// The skill's method that changes its value by an item's points (__thiscall on the skill, points).
// Elven Sight and Ranger sight have the same code, told apart by the table's name.
inline constexpr std::string_view kSightStepPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 14 64 A3 00 00 00 00 8B F9 "
    "8B 5C 24 24 8B 77 20 53 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 8B 80 B4 04 00 00 8B 08 A1 ?? ?? ?? ?? 8B 11 8B 48 0C 8B 2C "
    "91 B8 01 00 00 00 84 05 ?? ?? ?? ?? 75 24 09 05 ?? ?? ?? ?? 6A 00 68 ?? ?? ?? ?? B9 ?? ?? ?? ?? C7 44 24 24 00 00 "
    "00 00 E8 ?? ?? ?? ?? A3 ?? ?? ?? ?? 85 DB 7D 36";
inline constexpr std::string_view kResistanceStepPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 14 64 A3 00 00 00 00 8B D9 "
    "8B 44 24 24 8B 7B 20 50 E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 8B 81 B4 04 00 00 8B 10 8B 02 8B 0D ?? ?? ?? ?? 8B 51 0C "
    "8B 34 82 B8 01 00 00 00 84 05 ?? ?? ?? ?? 75 29 09 05 ?? ?? ?? ?? 6A 00 68 ?? ?? ?? ?? B9 ?? ?? ?? ?? C7 44 24 24 "
    "00 00 00 00 E8 ?? ?? ?? ?? 8B E8 89 2D ?? ?? ?? ??";

// Where the operands stand in the two methods.
struct StepOperands {
    std::size_t view;       // global: object whose +0x4B4 leads to the hero's number
    std::size_t agents;     // global: the agent table
    std::size_t tableName;  // name of the step table in props.000
    std::size_t table;      // global: the step table, filled by the method's first run
};
inline constexpr StepOperands kSightStepOperands{0x34, 0x41, 0x63, 0x7A};
inline constexpr StepOperands kResistanceStepOperands{0x35, 0x45, 0x65, 0x7F};
inline constexpr std::string_view kElvenSightTable = "IncreasedRangeBoost";
inline constexpr std::string_view kRangerSightTable = "RangersightBoost";
inline constexpr std::string_view kAntimagicTable = "AntimagicBoost";

inline constexpr std::size_t kViewHeroField = 0x4B4;
inline constexpr int kPointsPerStep = 20;

struct StepMethod {
    void* method = nullptr;
    const char* skill = "";
    bool resistances = false;  // the four base resistances, else the base sight
    void* const* view = nullptr;
    void* const* agents = nullptr;
    const int* const* table = nullptr;
};
inline constexpr std::size_t kStepMethods = 3;

// Hooks the methods (at most kStepMethods). hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallSkillStepFixAt(std::span<const StepMethod> methods);

// Applies [Fixes] ItemSkillRemoval (1 = on, default).
bool InstallSkillStepFix();

}  // namespace ddmod::features
