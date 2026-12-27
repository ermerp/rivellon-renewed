#include "features/disguise.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall.
using ShapeFn = void(__thiscall*)(void* hero, int shape);
using EnemyFn = int(__thiscall*)(void* relations, const void* one, const void* other);

ShapeFn g_shape = nullptr;
void* const* g_agents = nullptr;
EnemyTest g_enemies;

template <typename T>
T Read(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(base) + offset, sizeof(value));
    return value;
}

bool Enemies(const void* one, const void* other) {
    const auto test = reinterpret_cast<EnemyFn>(g_enemies.test);
    return test(g_enemies.relations, one, other) || test(g_enemies.relations, other, one);
}

void __fastcall ShapeDetour(void* hero, void* /*edx*/, int shape) {
    const void* before = Read<const void*>(hero, kAgentAlignment);
    g_shape(hero, shape);
    const void* after = Read<const void*>(hero, kAgentAlignment);
    if (!before || !after || before == after || !*g_agents) return;
    // A frog is nobody's enemy: then the creatures go on fighting for him. On the way back all come along.
    if (shape != kOwnShape && !Enemies(before, after)) return;
    const int number = Read<std::uint16_t>(hero, kAgentOwnNumber);
    auto* const* agents = Read<std::uint8_t* const*>(*g_agents, kTableAgents);
    const int count = Read<int>(*g_agents, kTableCount);
    int changed = 0;
    for (int i = 0; agents && i < count; ++i) {
        std::uint8_t* agent = agents[i];
        if (!agent || agent == hero || Read<int>(agent, kAgentMaster) != number ||
            Read<const void*>(agent, kAgentAlignment) != before) {
            continue;
        }
        std::memcpy(agent + kAgentAlignment, &after, sizeof(after));
        ++changed;
    }
    if (changed) log::Debug("Shape {}: {} summoned creatures change sides with the hero", shape, changed);
}

}  // namespace

bool InstallDisguiseAt(void* shape, void* const* agents, const EnemyTest& enemies) {
    g_agents = agents;
    g_enemies = enemies;
    return hooks::CreateRaw("HeroShape", shape, reinterpret_cast<void*>(&ShapeDetour), reinterpret_cast<void**>(&g_shape)) &&
           hooks::Enable("HeroShape");
}

void InstallDisguise() {
    if (!config::GetBool("Fixes", "SummonsInDisguise", true)) {
        log::Info("Summoned creatures and the hero's other shapes: as in the original ([Fixes] SummonsInDisguise=0)");
        return;
    }
    const std::uintptr_t shape = game::Resolve({"HeroShape", kShapePattern, 0, kShapeRva});
    const std::uintptr_t part = game::Resolve({"DivineDeathAgents", kDivineDeathAgentsPattern, 0, kDivineDeathAgentsRva});
    const EnemyTest enemies = ResolveEnemyTest();
    void* const* agents = nullptr;
    if (part) std::memcpy(&agents, reinterpret_cast<const void*>(part + kDivineDeathAgentsOperand), sizeof(agents));
    if (shape && agents && enemies.test && InstallDisguiseAt(reinterpret_cast<void*>(shape), agents, enemies)) {
        log::Info("Summoned creatures stay friends of a hero in another shape ([Fixes] SummonsInDisguise=1)");
    } else {
        log::Warn("Summoned creatures and the hero's other shapes: game code not found - as in the original");
    }
}

}  // namespace ddmod::features
