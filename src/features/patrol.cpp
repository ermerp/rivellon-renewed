#include "features/patrol.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using RepairFn = void(__thiscall*)(void* agent);

constexpr std::size_t kFirstJump = 9;  // word of the first jump, which waits there: "jump to 9"
constexpr std::int16_t kJump = 0x6D;

RepairFn g_repair = nullptr;

template <typename T>
T Get(const void* agent, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(agent) + offset, sizeof(value));
    return value;
}

// Words per command, only for those the two scripts consist of; 0 = another one.
std::size_t CommandLength(std::int16_t command) {
    switch (command) {
        case 7: case 12: case 103: return 1;
        case 1: case 2: case 78: case 79: case 98: case kJump: return 2;
        case 4: return 3;
        default: return 0;
    }
}

void __fastcall RepairDetour(void* agent, void* /*edx*/) {
    g_repair(agent);
    const int before = Get<std::int16_t>(agent, kAgentScriptPosition);
    if (RepairPatrol(agent)) {
        log::Info("Verdistis patrol: guard {} stood in the middle of a command ({}), corrected",
                  Get<std::uint16_t>(agent, kAgentNumber), before);
    }
}

}  // namespace

int PatrolPosition(std::span<const std::int16_t> script, int position) {
    if (script.size() <= kFirstJump + 1 || script[kFirstJump] != kJump ||
        script[kFirstJump + 1] != static_cast<std::int16_t>(kFirstJump)) {
        return position;
    }
    bool starts = false;
    std::size_t at = 0;
    while (at < script.size()) {
        const std::size_t length = CommandLength(script[at]);
        if (!length) return position;  // not the script known here
        if (static_cast<int>(at) == position) starts = true;
        at += length;
    }
    return at == script.size() && !starts ? static_cast<int>(kFirstJump) : position;
}

bool RepairPatrol(void* agent) {
    const auto number = Get<std::uint16_t>(agent, kAgentNumber);
    const auto* name = Get<const char*>(agent, kAgentName);
    const char* expected = number == 496 ? "Verdistis Patrol1" : number == 499 ? "Verdistis Patrol4" : nullptr;
    if (!expected || !name || std::strcmp(name, expected) != 0) return false;
    const auto* words = Get<const std::int16_t*>(agent, kAgentScript);
    const auto count = Get<std::int16_t>(agent, kAgentScriptCount);
    if (!words || count <= 0) return false;
    const std::span script(words, static_cast<std::size_t>(count));
    bool changed = false;
    for (const std::size_t offset : {kAgentScriptPosition, kAgentScriptRestart}) {
        const auto is = Get<std::int16_t>(agent, offset);
        const auto should = static_cast<std::int16_t>(PatrolPosition(script, is));
        if (is == should) continue;
        std::memcpy(static_cast<std::uint8_t*>(agent) + offset, &should, sizeof(should));
        changed = true;
    }
    return changed;
}

bool InstallPatrolFixAt(void* repair) {
    return hooks::CreateRaw("PatrolRepair", repair, reinterpret_cast<void*>(&RepairDetour),
                            reinterpret_cast<void**>(&g_repair)) &&
           hooks::Enable("PatrolRepair");
}

bool InstallPatrolFix() {
    if (!config::GetBool("Fixes", "VerdistisPatrol", true)) {
        log::Info("Verdistis patrol: as in the original ([Fixes] VerdistisPatrol=0)");
        return false;
    }
    const std::uintptr_t repair = game::Resolve({"PatrolRepair", kPatrolRepairPattern, 0, kPatrolRepairRva});
    if (!repair || !InstallPatrolFixAt(reinterpret_cast<void*>(repair))) {
        log::Warn("Verdistis patrol: game code not found or not changed - as in the original");
        return false;
    }
    log::Info("Verdistis patrol: guards in the middle of a command are corrected on loading ([Fixes] VerdistisPatrol=1)");
    return true;
}

}  // namespace ddmod::features
