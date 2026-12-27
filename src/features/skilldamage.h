#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace ddmod::features {

// Fixes: passive skills that do not do the damage their text promises (docs/re/skill-damage.md).
//   True Shot            always gives the first step's bonus and never the random part
//   Crossbow Expertise   shortens the pause between shots, but never adds its damage
//   Lightning Damage     never strikes in the hero's hits
//   Shield Expertise     a bash lacks its random part
//   thrown spear         does a share of a fixed 100 instead of the spear's damage
// All values come from the game's own step tables (dat\props.000).

// Adds up the damage of a shot (__thiscall on the shooter's stats; int* damage).
inline constexpr std::string_view kShotDamagePattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 51 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 18 64 A3 00 00 00 00 8B "
    "D9 8B 03 8B 50 04 FF D2 8B 6C 24 28 C7 45 00 00 00 00 00";
inline constexpr std::uint32_t kShotDamageRva = 0x15A530;
// Its part for True Shot, which names the skills, the tables and the functions for both.
inline constexpr std::string_view kShotSkillPattern =
    "8B 0D ?? ?? ?? ?? 6A 4A E8 ?? ?? ?? ?? 85 C0 0F 84 ?? ?? ?? ?? 8B 48 20 B8 67 66 66 66 F7 E9 C1 FA 03 8B F2 C1 EE "
    "1F 03 F2 F6 05 ?? ?? ?? ?? 01 75 2D 83 0D ?? ?? ?? ?? 01 6A 00 68 ?? ?? ?? ?? B9 ?? ?? ?? ?? C7 44 24 28 00 00 00 "
    "00 E8";
inline constexpr std::uint32_t kShotSkillRva = 0x15A690;
// Offsets in the shot function.
inline constexpr std::size_t kShotViewOperand = 0x3A;         // global: object whose +0x4B4 leads to the hero's party
inline constexpr std::size_t kShotRandomCall = 0xC2;          // the game's rand
inline constexpr std::size_t kShotSkillPart = 0x160;          // where kShotSkillPattern stands
inline constexpr std::size_t kShotSkillsOperand = 0x162;      // global: skill manager
inline constexpr std::size_t kShotFindSkillCall = 0x168;      // skill by id (__thiscall on the manager)
inline constexpr std::size_t kShotPropsOperand = 0x1A1;       // the object with the step tables
inline constexpr std::size_t kShotFindTableCall = 0x1AD;      // table by name (__thiscall on it; name, int* or 0)
inline constexpr std::size_t kShotSummonShareOperand = 0x1FE; // global: share of the hero's skills a summoned creature has
// Kind of a weapon (__thiscall on an object it does not use; the item).
inline constexpr std::string_view kWeaponKindPattern =
    "83 EC 18 53 55 56 8B 74 24 28 8B 8E B0 00 00 00 2B 8E AC 00 00 00 B8 AB AA AA 2A F7 E9 D1 FA 8B C2 57 83 CF FF C1 "
    "E8 1F 03 C2 89 7C 24 10 89 44 24 20 0F 84";
inline constexpr std::uint32_t kWeaponKindRva = 0x179EE0;

// The hero's hit hands over the lightning skill: the fifth argument is 0, and then lightning never strikes.
inline constexpr std::string_view kLightningHitPattern =
    "8B 4E 70 8B 57 70 55 55 50 6A 1A 51 52 B9 ?? ?? ?? ?? E8";
inline constexpr std::uint32_t kLightningHitRva = 0x15D198;
inline constexpr std::size_t kLightningArgumentOffset = 7;
inline constexpr std::uint8_t kPushZeroRegister = 0x55;    // push ebp, 0 in this function
inline constexpr std::uint8_t kPushTargetRegister = 0x57;  // push edi, a stats object, so never 0

// The shield bash: rolls the chance, then adds the table's fixed damage.
inline constexpr std::string_view kShieldBashPattern =
    "E8 ?? ?? ?? ?? 99 B9 64 00 00 00 F7 F9 A1 ?? ?? ?? ?? 3B 14 06 7D 0D 8B 0D ?? ?? ?? ?? 8B 14 0E 01 54 24 4C";
inline constexpr std::uint32_t kShieldBashRva = 0x15D3F0;
inline constexpr std::size_t kShieldBashAddOffset = 0x17;  // 13 bytes that load and add the damage
inline constexpr std::size_t kShieldBashTableOperand = 0x19;

// The thrown spear: 100, or the weapon's damage under a condition the hero never meets.
inline constexpr std::string_view kSpearThrowPattern =
    "B8 64 00 00 00 89 44 24 2C F6 83 20 02 00 00 40 74 17 83 7B 28 00 74 11 8B 4B 2C 8D 54 24 2C 52 E8";
inline constexpr std::uint32_t kSpearThrowRva = 0xDDD1F;
inline constexpr std::size_t kSpearConditionOffset = 0x16;  // the jump of the second condition, 2 bytes
// Reads dat\props.000 (__thiscall on the object with the step tables; two paths). Operand +2: "is read".
inline constexpr std::string_view kPropsLoadPattern =
    "83 3D ?? ?? ?? ?? 00 56 8B F1 75 50 57 E8 ?? ?? ?? ?? 8B 7C 24 10 85 FF 74 31 57 8B CE E8";
inline constexpr std::uint32_t kPropsLoadRva = 0x100EB0;
inline constexpr std::size_t kPropsLoadedOperand = 2;

inline constexpr int kTrueShotSkill = 0x4A;
inline constexpr int kCrossbowSkill = 0x47;
inline constexpr int kSummonSkill = 0x20;
inline constexpr int kCrossbowKind = 0x4E;

inline constexpr std::size_t kSkillPointsField = 0x20;
inline constexpr std::size_t kStatsAgentField = 0x70;
inline constexpr std::size_t kStatsWeaponField = 0xFC;
inline constexpr std::size_t kViewPartyField = 0x4B4;
inline constexpr std::size_t kPartyEntrySize = 0x18;     // agent number, flags, ...
inline constexpr std::uint8_t kPartyNoSkills = 0x38;     // flags of members the game gives no skills
inline constexpr int kDamageSteps = 5;

// Entry of a step table for a skill's points (20 per step).
int StepEntry(const int* table, int points);

// The game's things the fixes use.
struct SkillGame {
    void* const* skills = nullptr;
    void* const* view = nullptr;
    void* props = nullptr;
    const int* const* summonShare = nullptr;
    void* findSkill = nullptr;
    void* findTable = nullptr;
    void* random = nullptr;
    void* weaponKind = nullptr;
};

// Place in the hero's party: 0 the hero, above that a summoned creature, -1 neither or without skills.
int PartyPlace(const void* view, int agent);

// Hooks the damage of shots. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallShotSkillsAt(void* shotDamage, const SkillGame& game, bool trueShot, bool crossbow);

// Lets the lightning skill roll its chance. `hit`: match of kLightningHitPattern. For the unit tests.
bool InstallLightningAt(std::uintptr_t hit);

// Adds the random part to a bash. `bash`: match of kShieldBashPattern. For the unit tests.
bool InstallShieldBashAt(std::uintptr_t bash, const SkillGame& game);

enum class SpearThrow { Original, Text, Strong };
SpearThrow ParseSpearThrow(std::string_view text, bool& valid);

// Strong: raises the shares so that the first step starts at 100 % (60-100 becomes 100-140). Calling it
// again changes nothing.
void RaiseSpearShares(std::span<int, kDamageSteps> shares);

// The spear's own damage for a throw. `spear`: match of kSpearThrowPattern. For the unit tests.
bool InstallSpearDamageAt(std::uintptr_t spear);

// Applies [Fixes] TrueShot, CrossbowExpertise, LightningDamage, ShieldExpertise (1 = on, default) and
// SpearThrow (original = default, text, strong).
void InstallSkillDamage();

}  // namespace ddmod::features
