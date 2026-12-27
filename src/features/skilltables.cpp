#include "features/skilltables.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall.
using TickFn = int(__cdecl*)(void* spell);
using StaminaFn = void(__thiscall*)(void* agent);
using FindSkillFn = const void*(__thiscall*)(void* skills, int id);
using FindTableFn = int*(__thiscall*)(void* props, const char* name, int* count);
using EnemyFn = int(__thiscall*)(void* relations, const void* one, const void* other);
using DamageFn = void(__thiscall*)(void* agent, void* attacker, int damage, int kind, int effects, int force);
using RandomFn = int(__cdecl*)();

SkillGame g_game;
TickFn g_banish = nullptr, g_divineDeath = nullptr;
StaminaFn g_stamina = nullptr;
FindTableFn g_findTable = nullptr;
const int** g_banishTable = nullptr;
void* const* g_agents = nullptr;
EnemyTest g_enemies;

int g_logs = 0;
constexpr int kMaxLogs = 200;  // per session, [General] Debug=1 only

template <typename T>
T Read(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(base) + offset, sizeof(value));
    return value;
}

template <typename T>
T Operand(std::uintptr_t at) {
    return reinterpret_cast<T>(Read<std::uintptr_t>(reinterpret_cast<const void*>(at), 0));
}

const int* Table(const char* name) {
    return reinterpret_cast<FindTableFn>(g_game.findTable)(g_game.props, name, nullptr);
}

int Roll(int range) { return range > 0 ? reinterpret_cast<RandomFn>(g_game.random)() % range : 0; }

// Does the spell act in the coming tick?
bool ActsNow(const void* spell) {
    const void* data = Read<const void*>(spell, kSpellData);
    const void* caster = Read<const void*>(spell, kSpellCaster);
    return data && caster && Read<int>(data, kSpellDataLeft) != 0 && Read<int>(data, kSpellDataDelay) == 1 &&
           (Read<std::uint8_t>(caster, kReferenceFlags) & kReferenceIsAgent);
}

std::uint8_t* Agent(const void* table, int number) {
    if (!table || number < 0 || number >= Read<int>(table, kTableCount)) return nullptr;
    auto* const* agents = Read<std::uint8_t* const*>(table, kTableAgents);
    return agents ? agents[number] : nullptr;
}

// Only the hero's own spells gain. Black zombies cast Divine Death at him, and he takes no harm from it in the
// original.
std::uint8_t* HeroAsCaster(const void* spell) {
    std::uint8_t* caster = Agent(*g_agents, Read<int>(Read<const void*>(spell, kSpellCaster), kReferenceAgent));
    return caster && (Read<std::uint32_t>(caster, kAgentFlags) & kAgentHero) ? caster : nullptr;
}

int __cdecl BanishDetour(void* spell) {
    static const int* random = nullptr;
    if (!spell || !*g_banishTable || !ActsNow(spell) || !HeroAsCaster(spell)) return g_banish(spell);
    if (!random) random = Table("BanishRandomDamage");
    if (!random) return g_banish(spell);
    // The game reads its table once per cast: for this tick it gets a copy with the roll in it.
    const int* table = *g_banishTable;
    std::array<int, kDamageSteps> rolled{};
    const int extra = Roll(StepEntry(random, Read<int>(Read<const void*>(spell, kSpellData), kSpellDataPoints)));
    for (int step = 0; step < kDamageSteps; ++step) rolled[step] = table[step] + extra;
    *g_banishTable = rolled.data();
    const int result = g_banish(spell);
    *g_banishTable = table;
    if (g_logs < kMaxLogs && ++g_logs) log::Debug("Banish: +{}", extra);
    return result;
}

int __cdecl DivineDeathDetour(void* spell) {
    static const int* fixed = nullptr;
    static const int* random = nullptr;
    std::uint8_t* attacker = spell && ActsNow(spell) ? HeroAsCaster(spell) : nullptr;
    if (!attacker) return g_divineDeath(spell);
    if (!fixed) fixed = Table("DivineDeathDamage");
    if (!random) random = Table("DivineDeathRandomDamage");
    if (!fixed || !random) return g_divineDeath(spell);
    const int casterNumber = Read<int>(Read<const void*>(spell, kSpellCaster), kReferenceAgent);
    const int points = Read<int>(Read<const void*>(spell, kSpellData), kSpellDataPoints);
    std::vector<int> targets;
    const auto* references = Read<const std::uint8_t*>(spell, kSpellTargets);
    for (int i = 0; references && i < Read<int>(spell, kSpellTargetCount); ++i) {
        targets.push_back(Read<int>(references + i * kReferenceSize, kReferenceAgent));
    }
    const int result = g_divineDeath(spell);
    for (const int number : targets) {
        std::uint8_t* agent = number == casterNumber ? nullptr : Agent(*g_agents, number);
        if (!agent || (Read<std::uint32_t>(agent, kAgentFlags) & kAgentGone)) continue;
        // The spell spares persons with a name of their own; the damage is for them only if they are enemies.
        if (number < Read<int>(*g_agents, kTableFirstNameless) &&
            !reinterpret_cast<EnemyFn>(g_enemies.test)(g_enemies.relations, Read<const void*>(attacker, kAgentAlignment),
                                                       Read<const void*>(agent, kAgentAlignment))) {
            continue;
        }
        const int damage = StepEntry(fixed, points) + Roll(StepEntry(random, points));
        if (g_logs < kMaxLogs && ++g_logs) log::Debug("Divine Death: {} damage to agent {}", damage, number);
        Read<const DamageFn*>(agent, 0)[kAgentDamageSlot](agent, attacker, damage, kSpiritDamage, 0, 0);
    }
    return result;
}

void __fastcall StaminaDetour(void* agent, void* /*edx*/) {
    static const int* cost = nullptr;
    const void* skill = nullptr;
    if (agent && (Read<std::uint32_t>(agent, kAgentState) & kAgentInShadows) && *g_game.skills) {
        skill = reinterpret_cast<FindSkillFn>(g_game.findSkill)(*g_game.skills, kShadowsSkill);
        if (skill && !cost) cost = Table("HideInShadowsRate");
    }
    if (!skill || !cost) return g_stamina(agent);
    // The game takes 5, and ends the skill if there is less. What the step saves is added before.
    const int saved = kShadowsCost - std::clamp(StepEntry(cost, Read<int>(skill, kSkillPointsField)), 0, kShadowsCost);
    auto* stamina = reinterpret_cast<int*>(static_cast<std::uint8_t*>(agent) + kAgentStamina);
    const int raised = *stamina + saved;
    *stamina = raised;
    g_stamina(agent);
    // Too heavy a load costs 10 whatever the skill.
    if (raised - *stamina > kShadowsCost) *stamina = std::max(*stamina - saved, 0);
}

int* __fastcall FindTableDetour(void* props, void* /*edx*/, const char* name, int* count) {
    int* table = g_findTable(props, name, count);
    if (table && name && _stricmp(name, kScorpionTable) == 0) {
        if (std::equal(kScorpionHitPoints.begin(), kScorpionHitPoints.end(), table)) {
            std::copy(kScorpionLevels.begin(), kScorpionLevels.end(), table);
        } else if (!std::equal(kScorpionLevels.begin(), kScorpionLevels.end(), table)) {
            static bool told = false;
            if (!told) log::Warn("Scorpion Trap: changed game data (dat\\props.000) - left as it is");
            told = true;
        }
    }
    return table;
}

template <typename Fn>
bool Hook(const char* name, void* target, void* detour, Fn& original) {
    return hooks::CreateRaw(name, target, detour, reinterpret_cast<void**>(&original)) && hooks::Enable(name);
}

bool IsOn(const char* key, const char* what, bool preset) {
    if (config::GetBool("Fixes", key, preset)) return true;
    log::Info("{}: as in the original ([Fixes] {}=0)", what, key);
    return false;
}

}  // namespace

EnemyTest ResolveEnemyTest() {
    const std::uintptr_t at = game::Resolve({"EnemyTest", kEnemyTestPattern, 0, kEnemyTestRva});
    if (!at) return {};
    const std::uintptr_t call = at + kEnemyTestCall;
    return {Operand<void*>(at + kEnemyTestRelations),
            reinterpret_cast<void*>(call + 5 + Read<std::int32_t>(reinterpret_cast<const void*>(call), 1))};
}

void* const* ResolveAgents() {
    const std::uintptr_t part = game::Resolve({"DivineDeathAgents", kDivineDeathAgentsPattern, 0, kDivineDeathAgentsRva});
    return part ? Operand<void* const*>(part + kDivineDeathAgentsOperand) : nullptr;
}

bool InstallBanishAt(void* tick, const int** table, void* const* agents, const SkillGame& game) {
    g_game = game;
    g_agents = agents;
    g_banishTable = table;
    return Hook("BanishTick", tick, reinterpret_cast<void*>(&BanishDetour), g_banish);
}

bool InstallDivineDeathAt(void* tick, void* const* agents, const EnemyTest& enemies, const SkillGame& game) {
    g_game = game;
    g_agents = agents;
    g_enemies = enemies;
    return Hook("DivineDeathTick", tick, reinterpret_cast<void*>(&DivineDeathDetour), g_divineDeath);
}

bool InstallShadowsCostAt(void* stamina, const SkillGame& game) {
    g_game = game;
    return Hook("HeroStamina", stamina, reinterpret_cast<void*>(&StaminaDetour), g_stamina);
}

bool InstallScorpionAt(void* findTable) {
    return Hook("FindTable", findTable, reinterpret_cast<void*>(&FindTableDetour), g_findTable);
}

void InstallSkillTables() {
    const bool banish = IsOn("BanishDamage", "Banish", true), death = IsOn("DivineDeathDamage", "Divine Death", true),
               shadows = IsOn("EmbraceShadows", "Embrace Shadows", true), scorpion = IsOn("ScorpionTrap", "Scorpion Trap", false);
    SkillGame game;
    const bool found = (banish || death || shadows) && ResolveSkillGame(game);
    void* const* agents = banish || death ? ResolveAgents() : nullptr;
    if (banish) {
        const std::uintptr_t tick = game::Resolve({"BanishTick", kBanishTickPattern, 0, kBanishTickRva});
        const std::uintptr_t part = game::Resolve({"BanishTable", kBanishTablePattern, 0, kBanishTableRva});
        if (found && agents && tick && part == tick + kBanishTablePart &&
            InstallBanishAt(reinterpret_cast<void*>(tick), Operand<const int**>(part + kBanishTableOperand), agents, game)) {
            log::Info("Banish: does its random damage too ([Fixes] BanishDamage=1)");
        } else {
            log::Warn("Banish: game code not found - as in the original");
        }
    }
    if (death) {
        const std::uintptr_t tick = game::Resolve({"DivineDeathTick", kDivineDeathTickPattern, 0, kDivineDeathTickRva});
        const EnemyTest enemies = ResolveEnemyTest();
        if (found && agents && tick && enemies.test &&
            InstallDivineDeathAt(reinterpret_cast<void*>(tick), agents, enemies, game)) {
            log::Info("Divine Death: who does not die of the hero's spell gets the damage ([Fixes] DivineDeathDamage=1)");
        } else {
            log::Warn("Divine Death: game code not found - as in the original");
        }
    }
    if (shadows) {
        const std::uintptr_t stamina = game::Resolve({"HeroStamina", kStaminaPattern, 0, kStaminaRva});
        if (found && stamina && InstallShadowsCostAt(reinterpret_cast<void*>(stamina), game)) {
            log::Info("Embrace Shadows: every step costs its own stamina ([Fixes] EmbraceShadows=1)");
        } else {
            log::Warn("Embrace Shadows: game code not found - as in the original");
        }
    }
    if (scorpion) {
        const std::uintptr_t find = game::Resolve({"FindTable", kFindTablePattern, 0, kFindTableRva});
        if (find && InstallScorpionAt(reinterpret_cast<void*>(find))) {
            log::Info("Scorpion Trap: scorpions with 100 to 500 hit points ([Fixes] ScorpionTrap=1)");
        } else {
            log::Warn("Scorpion Trap: game code not found - as in the original");
        }
    }
}

}  // namespace ddmod::features
