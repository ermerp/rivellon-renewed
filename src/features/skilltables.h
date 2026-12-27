#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "features/skilldamage.h"

namespace ddmod::features {

// Fixes: skills and spells whose step table (dat\props.000) the game does not read, or reads as something
// else (docs/re/skill-tables.md).
//   Banish            the damage lacks its random part
//   Divine Death      who resists death gets no damage at all
//   Embrace Shadows   costs the stamina of step 1 at every step
//   Scorpion Trap     the hit points of the table become the scorpion's level

// A running spell, as the tick functions of the effects get it (__cdecl; result: over or not).
inline constexpr std::size_t kSpellCaster = 0x00;       // reference to the caster
inline constexpr std::size_t kSpellTargetCount = 0x04;
inline constexpr std::size_t kSpellTargets = 0x08;      // references, kReferenceSize each
inline constexpr std::size_t kSpellData = 0x0C;
inline constexpr std::size_t kReferenceSize = 0x58;
inline constexpr std::size_t kReferenceAgent = 0x20;    // number in the agent table
inline constexpr std::size_t kReferenceFlags = 0x3C;
inline constexpr std::uint8_t kReferenceIsAgent = 4;
inline constexpr std::size_t kSpellDataPoints = 0x14;   // the skill's points, 20 per step
inline constexpr std::size_t kSpellDataLeft = 0x3C;     // 0 = over
inline constexpr std::size_t kSpellDataDelay = 0x40;    // counts down, the spell acts when it reaches 0

// Banish's tick: takes the damage from the step table once per cast.
inline constexpr std::string_view kBanishTickPattern =
    "83 EC 0C 55 56 8B 74 24 18 8B 6E 0C 83 7D 3C 00 75 0B 5E B8 02 00 00 00 5D 83 C4 0C C3 8B 45 40 85 C0 0F 84 3C 01 00 00";
inline constexpr std::uint32_t kBanishTickRva = 0xD7FF0;
inline constexpr std::string_view kBanishTablePattern = "F7 E9 8B 0D ?? ?? ?? ?? 53 8B 5E 08 57 8B 7E 04 6B FF 58";
inline constexpr std::uint32_t kBanishTableRva = 0xD805E;
inline constexpr std::size_t kBanishTablePart = kBanishTableRva - kBanishTickRva;
inline constexpr std::size_t kBanishTableOperand = 4;   // global: the table of the fixed damage

// Divine Death's tick: kills whoever's spirit resistance is below the table's value.
inline constexpr std::string_view kDivineDeathTickPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 51 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 18 64 A3 00 00 00 00 8B "
    "54 24 28 8B 72 0C 83 7E 3C 00 89 74 24 14 75 19 B8 02 00 00 00 8B 4C 24 18 64 89 0D 00 00 00 00 59 5F 5E 5D 5B 83 "
    "C4 10 C3 8B 46 40 85 C0 0F 84 70 01 00 00";
inline constexpr std::uint32_t kDivineDeathTickRva = 0xDCFD0;
inline constexpr std::string_view kDivineDeathAgentsPattern =
    "8B 51 34 8B 0D ?? ?? ?? ?? 3B 14 81 7D 76 0F B7 96 14 02 00 00 A1 ?? ?? ?? ?? 3B 50 14 7C 65";
inline constexpr std::uint32_t kDivineDeathAgentsRva = 0xDD0F4;
inline constexpr std::size_t kDivineDeathAgentsPart = kDivineDeathAgentsRva - kDivineDeathTickRva;
inline constexpr std::size_t kDivineDeathAgentsOperand = 0x16;  // global: the agent table

// The test whether two alignments are enemies (__thiscall on the relations; two alignments), in the fight's tick.
inline constexpr std::string_view kEnemyTestPattern =
    "8B 49 30 8B 50 30 51 52 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 75 20 89 6E 04";
inline constexpr std::uint32_t kEnemyTestRva = 0x15CED;
inline constexpr std::size_t kEnemyTestRelations = 9;   // the object itself, not a pointer to it
inline constexpr std::size_t kEnemyTestCall = 13;

// The hero's stamina, once per tick (__thiscall on the hero).
inline constexpr std::string_view kStaminaPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 53 55 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 44 24 14 64 A3 00 00 00 00 8B F1 "
    "8B 5E 2C 8B 03 8B 50 04 8B CB";
inline constexpr std::uint32_t kStaminaRva = 0x2AF30;

// A step table by its name (__thiscall on the tables; name, int* or 0).
inline constexpr std::string_view kFindTablePattern =
    "83 3D ?? ?? ?? ?? 00 53 56 57 8B F9 75 0F 68 ?? ?? ?? ?? 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 5C 24 10 33 F6 39 77 04 "
    "7E 1B";
inline constexpr std::uint32_t kFindTableRva = 0x100F10;

// Agent table and agents.
inline constexpr std::size_t kTableAgents = 0x0C;
inline constexpr std::size_t kTableCount = 0x10;
inline constexpr std::size_t kTableFirstNameless = 0x14;  // persons with a name of their own stand before it
inline constexpr std::size_t kAgentAlignment = 0x30;
inline constexpr std::size_t kAgentMaster = 0x1B0;        // number of the one who summoned it, or -1
inline constexpr std::size_t kAgentOwnNumber = 0x214;        // 16 bits
inline constexpr std::size_t kAgentFlags = 0x220;
inline constexpr std::uint32_t kAgentGone = 0x190;        // dying, dead, or not to be hurt
inline constexpr std::size_t kAgentState = 0x224;
inline constexpr std::uint32_t kAgentInShadows = 0x10000000;
inline constexpr std::size_t kAgentStamina = 0x354;       // 300 for each point shown
inline constexpr std::size_t kAgentDamageSlot = 0x28 / sizeof(void*);  // attacker, damage, kind, 0, 0
inline constexpr int kSpiritDamage = 8;

inline constexpr int kShadowsSkill = 0x26;
inline constexpr int kShadowsCost = 5;                    // what the game takes per tick

// What the scorpion's hit points come to on average at these levels, by the game's own formula: 99, 201, 301,
// 402 and 500. In the game's table stand 100 to 500, which it takes as levels.
inline constexpr const char* kScorpionTable = "ScorpionHitpoints";
inline constexpr std::array<int, kDamageSteps> kScorpionHitPoints{100, 200, 300, 400, 500};
inline constexpr std::array<int, kDamageSteps> kScorpionLevels{14, 32, 49, 65, 80};

// Where the enemy test and its relations are.
struct EnemyTest {
    void* relations = nullptr;
    void* test = nullptr;
};
EnemyTest ResolveEnemyTest();

// Hooks, exposed for the unit tests. hooks::Init must have succeeded.
bool InstallBanishAt(void* tick, const int** table, const SkillGame& game);
bool InstallDivineDeathAt(void* tick, void* const* agents, const EnemyTest& enemies, const SkillGame& game);
bool InstallShadowsCostAt(void* stamina, const SkillGame& game);
bool InstallScorpionAt(void* findTable);

// Applies [Fixes] BanishDamage, DivineDeathDamage, EmbraceShadows (each 1 = on, default) and ScorpionTrap (0 = off,
// default: a rule of the game).
void InstallSkillTables();

}  // namespace ddmod::features
