#include "features/disguise.h"

#include <intrin.h>

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/scanner.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall.
using EnemyFn = int(__thiscall*)(void* relations, const void* one, const void* other);

EnemyFn g_enemy = nullptr;
void* const* g_agents = nullptr;
std::uintptr_t g_attackReturn = 0;

template <typename T>
T Read(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(base) + offset, sizeof(value));
    return value;
}

// Are these the hero's own side and the one he has taken with another shape? Called for every look around of every
// agent, so the usual case (his own shape) comes first.
bool HeroBetween(const void* one, const void* other) {
    const void* table = *g_agents;
    if (!table || Read<int>(table, kTableCount) <= 0) return false;
    const auto* agents = Read<const std::uint8_t* const*>(table, kTableAgents);
    const std::uint8_t* hero = agents ? agents[0] : nullptr;  // the hero is number 0; only he has the fields below
    if (!hero || !(Read<std::uint32_t>(hero, kAgentFlags) & kAgentHero) || !Read<int>(hero, kHeroShape)) return false;
    const void* own = Read<const void*>(hero, kHeroOwnAlignment);
    const void* taken = Read<const void*>(hero, kAgentAlignment);
    return own && taken && ((one == own && other == taken) || (one == taken && other == own));
}

int __fastcall EnemyDetour(void* relations, void* /*edx*/, const void* one, const void* other) {
    // An attack that is told "no enemy" would make the two sides enemies for good and tell the story about it.
    if (HeroBetween(one, other) && reinterpret_cast<std::uintptr_t>(_ReturnAddress()) != g_attackReturn) return 0;
    return g_enemy(relations, one, other);
}

}  // namespace

bool InstallDisguiseAt(void* enemyTest, void* const* agents, std::uintptr_t attackReturn) {
    g_agents = agents;
    g_attackReturn = attackReturn;
    return hooks::CreateRaw("EnemyTest", enemyTest, reinterpret_cast<void*>(&EnemyDetour),
                            reinterpret_cast<void**>(&g_enemy)) &&
           hooks::Enable("EnemyTest");
}

void InstallDisguise() {
    if (!config::GetBool("Fixes", "SummonsInDisguise", true)) {
        log::Info("Summoned creatures and the hero's other shapes: as in the original ([Fixes] SummonsInDisguise=0)");
        return;
    }
    const EnemyTest enemies = ResolveEnemyTest();
    void* const* agents = ResolveAgents();
    const std::uintptr_t attack = game::Resolve({"Attack", kAttackPattern, 0, kAttackRva});
    const std::uintptr_t call = attack + kAttackEnemyCall;
    if (enemies.test && agents && attack &&
        scanner::FollowRel32(call + 1) == reinterpret_cast<std::uintptr_t>(enemies.test) &&
        InstallDisguiseAt(enemies.test, agents, call + 5)) {
        log::Info("Summoned creatures stay friends of a hero in another shape ([Fixes] SummonsInDisguise=1)");
    } else {
        log::Warn("Summoned creatures and the hero's other shapes: game code not found - as in the original");
    }
}

}  // namespace ddmod::features
