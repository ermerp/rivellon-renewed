#include "features/frostresist.h"

#include <algorithm>
#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using StartFn = void*(__thiscall*)(void* effects, void* request);
StartFn g_start = nullptr;
void* const* g_agentManager = nullptr;
const int* const* g_thresholds = nullptr;

template <typename T>
T Read(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(base) + offset, sizeof(value));
    return value;
}

bool Resisted(const void* request) {
    if (!request || Read<int>(request, kRequestEffect) != kFrostEffect ||
        !(Read<std::uint32_t>(request, kRequestFlags) & kRequestTargetIsAgent) || !*g_agentManager || !*g_thresholds) {
        return false;
    }
    const int target = Read<int>(request, kRequestTarget);
    const void* const* agents = Read<const void* const*>(*g_agentManager, kAgentTable);
    const void* agent = agents && target >= 0 ? agents[target] : nullptr;
    const void* stats = agent ? Read<const void*>(agent, kAgentStats) : nullptr;
    if (!stats) return false;
    const int resistance = Read<int>(stats, kStatsSpiritResistance), strength = Read<int>(request, kRequestStrength);
    const bool resisted = ResistsFrost(resistance, strength, *g_thresholds);
    log::Debug("Frost: agent {}, strength {}, spirit resistance {}: {}", target, strength, resistance,
               resisted ? "resisted" : "takes effect");
    return resisted;
}

void* __fastcall StartDetour(void* effects, void* /*edx*/, void* request) {
    return Resisted(request) ? nullptr : g_start(effects, request);
}

}  // namespace

bool ResistsFrost(int spiritResistance, int strength, const int* thresholds) {
    if (strength >= kNoResistance) return false;
    return spiritResistance >= thresholds[std::clamp(strength / 20, 0, kFreezeLevels - 1)];
}

bool InstallFrostResistanceAt(void* effectStart, void* const* agentManager, const int* const* thresholds) {
    g_agentManager = agentManager;
    g_thresholds = thresholds;
    return hooks::CreateRaw("EffectStart", effectStart, reinterpret_cast<void*>(&StartDetour),
                            reinterpret_cast<void**>(&g_start)) &&
           hooks::Enable("EffectStart");
}

bool InstallFrostResistance() {
    if (!config::GetBool("Fixes", "FrostResistance", false)) {
        log::Info("Frost of weapons: ignores resistances, as in the original ([Fixes] FrostResistance=0)");
        return false;
    }
    const std::uintptr_t start = game::Resolve({"EffectStart", kEffectStartPattern, 0, kEffectStartRva});
    const std::uintptr_t check = game::Resolve({"FreezeCheck", kFreezeCheckPattern, 0, kFreezeCheckRva});
    if (!start || !check ||
        !InstallFrostResistanceAt(
            reinterpret_cast<void*>(start),
            Read<void* const*>(reinterpret_cast<const void*>(check), kFreezeAgentManagerOperand),
            Read<const int* const*>(reinterpret_cast<const void*>(check), kFreezeThresholdsOperand))) {
        log::Warn("Frost of weapons: game code not found - as in the original");
        return false;
    }
    log::Info("Frost of weapons, arrows and traps: spirit resistance counts as for Freeze ([Fixes] FrostResistance=1)");
    return true;
}

}  // namespace ddmod::features
