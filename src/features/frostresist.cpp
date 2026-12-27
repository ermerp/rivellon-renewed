#include "features/frostresist.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using StartFn = void*(__thiscall*)(void* effects, void* request);
using TickFn = int(__cdecl*)(void* effect);
using EndFn = void(__cdecl*)(void* effect);
StartFn g_start = nullptr;
TickFn g_frostTick = nullptr;
FrostRule g_rule = FrostRule::Spell;
void* const* g_agentManager = nullptr;
const int* const* g_thresholds = nullptr;

struct EffectParts { int before, onset, ice, tail; };

template <typename T>
T Read(const void* base, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(base) + offset, sizeof(value));
    return value;
}

template <typename T>
void Write(void* base, std::size_t offset, T value) {
    std::memcpy(static_cast<std::uint8_t*>(base) + offset, &value, sizeof(value));
}

// The agent a request is aimed at, or null.
void* TargetAgent(const void* request) {
    if (!request || !(Read<std::uint32_t>(request, kRequestFlags) & kRequestTargetIsAgent) || !*g_agentManager) return nullptr;
    const int target = Read<int>(request, kRequestTarget);
    void* const* agents = Read<void* const*>(*g_agentManager, kAgentTable);
    return agents && target >= 0 ? agents[target] : nullptr;
}

// Makes a frost that has just started let go of its target earlier; its whole length stays.
void Shorten(void* effect, int target, int strength, int resistance) {
    auto parts = Read<EffectParts>(effect, kEffectParts);
    const int others = parts.before + parts.onset + parts.tail, all = others + parts.ice;
    if (parts.tail != kFrostTail || parts.ice < 1 || parts.before < 1 || parts.onset != 0) {
        log::Warn("Frost: unexpected lengths {}/{}/{}/{} - left as they are", parts.before, parts.onset, parts.ice, parts.tail);
        return;
    }
    const int ice = std::clamp(FrozenTicks(resistance, all) - others, 1, parts.ice);
    parts.tail += parts.ice - ice;
    parts.ice = ice;
    Write(effect, kEffectParts, parts);
    log::Debug("Frost: agent {}, strength {}, spirit resistance {}: frozen for {} of {} ticks", target, strength, resistance,
               others + ice, all);
}

void* __fastcall StartDetour(void* effects, void* /*edx*/, void* request) {
    const void* agent = request && Read<int>(request, kRequestEffect) == kFrostEffect ? TargetAgent(request) : nullptr;
    const void* stats = agent ? Read<const void*>(agent, kAgentStats) : nullptr;
    if (!stats || !*g_thresholds) return g_start(effects, request);

    const int target = Read<int>(request, kRequestTarget), strength = Read<int>(request, kRequestStrength);
    const int resistance = Read<int>(stats, kStatsSpiritResistance);
    const bool graded = g_rule == FrostRule::Graded;
    if (graded ? resistance >= 100 : ResistsFrost(resistance, strength, *g_thresholds)) {
        log::Debug("Frost: agent {}, strength {}, spirit resistance {}: resisted", target, strength, resistance);
        return nullptr;
    }
    void* const effect = g_start(effects, request);
    if (effect && graded && resistance > 0) {
        Shorten(effect, target, strength, resistance);
    } else if (effect) {
        log::Debug("Frost: agent {}, strength {}, spirit resistance {}: takes effect", target, strength, resistance);
    }
    return effect;
}

// Only the graded rule: lets go of the target when the shortened frost is over; the rest is the pause. A mark
// that is set after that belongs to somebody else (the Freeze spell, a scene) and outlives the pause.
int __cdecl TickDetour(void* effect) {
    const int result = g_frostTick(effect);
    auto parts = Read<EffectParts>(effect, kEffectParts);
    const void* request = Read<const void*>(effect, kEffectRequest);
    // Only lengths that Shorten has written: a long tail, and just one of the first two parts, which the thaw swaps.
    // Without its record in dat\magic.cmp the game takes lengths of its own (16/16/64/16), which are not ours.
    const bool ours = parts.tail > kFrostTail && (parts.before == 0) != (parts.onset == 0);
    void* const agent = ours ? TargetAgent(request) : nullptr;
    if (!agent) return result;
    const auto marks = Read<std::uint32_t>(agent, kAgentFlags2);
    const bool thawed = parts.onset != 0;

    if (result == 0 && !thawed && Read<int>(request, kRequestTicksLeft) <= parts.tail - kFrostTail) {
        Write(agent, kAgentFlags2, marks & ~kAgentFrozen);
        std::swap(parts.before, parts.onset);  // the note that it is done; the sum, all that counts by now, stays
        Write(effect, kEffectParts, parts);
        log::Debug("Frost: agent {} thaws, safe from frost for {} ticks", Read<int>(request, kRequestTarget),
                   Read<int>(request, kRequestTicksLeft));
    } else if (result == kEffectOver && thawed && (marks & kAgentFrozen)) {
        // The game would now call the effect's end, which always takes the mark away. Called from here instead,
        // so that the mark can be put back; with 0 the game goes on just as it does after the end. A dying
        // target has lost the mark in the tick already, and a removed one never comes here.
        const auto end = Read<EndFn>(effect, kEffectEnd);
        if (!end) return result;
        end(effect);
        Write(agent, kAgentFlags2, Read<std::uint32_t>(agent, kAgentFlags2) | kAgentFrozen);
        log::Debug("Frost: agent {} is frozen by something else, stays so", Read<int>(request, kRequestTarget));
        return 0;
    }
    return result;
}

}  // namespace

bool ResistsFrost(int spiritResistance, int strength, const int* thresholds) {
    if (strength >= kNoResistance) return false;
    return spiritResistance >= thresholds[std::clamp(strength / 20, 0, kFreezeLevels - 1)];
}

int FrozenTicks(int spiritResistance, int ticks) {
    return (ticks * (100 - std::clamp(spiritResistance, 0, 100)) + 50) / 100;
}

bool InstallFrostResistanceAt(void* effectStart, void* const* agentManager, const int* const* thresholds, FrostRule rule,
                              void* frostTick) {
    g_agentManager = agentManager;
    g_thresholds = thresholds;
    g_rule = rule;
    if (rule == FrostRule::Graded && !frostTick) return false;
    if (rule == FrostRule::Graded &&
        !hooks::CreateRaw("FrostTick", frostTick, reinterpret_cast<void*>(&TickDetour), reinterpret_cast<void**>(&g_frostTick))) {
        return false;
    }
    const bool created =
        hooks::CreateRaw("EffectStart", effectStart, reinterpret_cast<void*>(&StartDetour), reinterpret_cast<void**>(&g_start));
    // Both or none; the tick first, because a frost that is shortened but never let go would only lose its picture.
    if (created && (rule != FrostRule::Graded || hooks::Enable("FrostTick")) && hooks::Enable("EffectStart")) return true;
    if (created) hooks::Remove("EffectStart");
    if (rule == FrostRule::Graded) hooks::Remove("FrostTick");
    return false;
}

bool InstallFrostResistance() {
    const bool graded = config::GetInt("Fixes", "FrostResistance", 0) == static_cast<int>(FrostRule::Graded);
    if (!graded && !config::GetBool("Fixes", "FrostResistance", false)) {
        log::Info("Frost of weapons: ignores resistances, as in the original ([Fixes] FrostResistance=0)");
        return false;
    }
    const std::uintptr_t start = game::Resolve({"EffectStart", kEffectStartPattern, 0, kEffectStartRva});
    const std::uintptr_t check = game::Resolve({"FreezeCheck", kFreezeCheckPattern, 0, kFreezeCheckRva});
    const std::uintptr_t tick = graded ? game::Resolve({"FrostTick", kFrostTickPattern, 0, kFrostTickRva}) : 0;
    if (!start || !check || (graded && !tick) ||
        !InstallFrostResistanceAt(
            reinterpret_cast<void*>(start),
            Read<void* const*>(reinterpret_cast<const void*>(check), kFreezeAgentManagerOperand),
            Read<const int* const*>(reinterpret_cast<const void*>(check), kFreezeThresholdsOperand),
            graded ? FrostRule::Graded : FrostRule::Spell, reinterpret_cast<void*>(tick))) {
        log::Warn("Frost of weapons: game code not found - as in the original");
        return false;
    }
    if (graded) {
        log::Info("Frost of weapons and traps: the more spirit resistance, the shorter ([Fixes] FrostResistance=2)");
    } else {
        log::Info("Frost of weapons and traps: spirit resistance counts as for Freeze ([Fixes] FrostResistance=1)");
    }
    return true;
}

}  // namespace ddmod::features
