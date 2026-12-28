#include "features/frostweapons.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iterator>
#include <random>
#include <vector>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using WeaponEffectFn = int(__thiscall*)(void* self, int source, int target, int effect, int strength, int more, int rest);
using EndFn = void(__cdecl*)(void* effect);
WeaponEffectFn g_weaponEffect = nullptr;
EndFn g_frostEnd = nullptr;
EndFn g_spellEnd = nullptr;
FrostGame g_game;
std::mt19937 g_dice;

struct Grade { int strength, percent, steps; };
constexpr Grade kGrades[] = {{20, 20, 45}, {40, 30, 65}, {60, 40, 90}, {80, 50, 110}};
// The safe time in percent of the frost: for persons with a name of their own, among them the bosses, and for all others.
constexpr int kSafeNamed = 200, kSafeOthers = 100;

struct EffectParts { int before, onset, ice, tail; };
constexpr EffectParts kFrostParts{1, 0, 0, 8};  // as in dat\magic.cmp; the ice takes the rest

// A target that was frozen by a weapon. It counts only for the same agent and at a time it covers. Loading does not
// clear it: if the other save has the same agent at the same address and a time in between, that agent stays safe
// for the rest of the time, 330 steps at most. It never freezes anybody.
struct Frozen {
    int target;
    const void* agent;
    int from, thaw, safeUntil;
};
std::vector<Frozen> g_frozen;

// A blow hands over the charms of the weapon one after the other. They share one roll, so the strongest frost
// decides, in whatever order they come.
struct Blow {
    int source = -1, target = -1, step = -1;
    bool open = false;  // the target could be frozen when the blow landed
    int roll = 0, steps = 0;
} g_blow;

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

template <typename T>
T Operand(std::uintptr_t at) {
    return reinterpret_cast<T>(Read<std::uintptr_t>(reinterpret_cast<const void*>(at), 0));
}

void* Agent(int number) {
    if (number < 0 || !*g_game.agents) return nullptr;
    void* const* agents = Read<void* const*>(*g_game.agents, kAgentTable);
    return agents ? agents[number] : nullptr;
}

// Persons with a name of their own stand first in the table; Divine Death spares them by the same mark.
bool HasName(int number) { return number < Read<int>(*g_game.agents, kTableFirstNameless); }

// The running effect of this kind on an agent, found as the game does it.
void* FindEffect(int kind, int target) {
    const void* manager = *g_game.effects;
    if (!manager) return nullptr;
    auto* effect = Read<std::uint8_t*>(manager, kEffectTable);
    for (int i = effect ? Read<int>(manager, kEffectPlaces) : 0; i > 0; --i, effect += kEffectSize) {
        const void* request = Read<const void*>(effect, kEffectRequest);
        const auto* aim = Read<const std::uint8_t*>(effect, kEffectTargets);
        if (!Read<int>(effect, kEffectInUse) || !request || !aim || Read<int>(request, kRequestEffect) != kind) continue;
        if (!(Read<std::uint32_t>(aim, kTargetFlags) & kTargetIsAgent)) continue;
        for (int k = Read<int>(effect, kEffectTargetCount); k > 0; --k, aim += kTargetSize) {
            if (Read<int>(aim, kTargetAgent) == target) return effect;
        }
    }
    return nullptr;
}

// Whether a Freeze spell holds this agent now: past its first two parts and neither over nor resisted.
bool HeldBySpell(int target) {
    const void* spell = FindEffect(kFreezeSpellEffect, target);
    if (!spell) return false;
    const auto parts = Read<EffectParts>(spell, kEffectParts);
    const int left = Read<int>(Read<const void*>(spell, kEffectRequest), kRequestStepsLeft);
    return left > 0 && left < parts.ice + parts.tail;
}

// Whether a frost holds this agent now, of a weapon or a trap.
bool HeldByFrost(int target) {
    const void* frost = FindEffect(kFrostEffect, target);
    return frost && Read<int>(Read<const void*>(frost, kEffectRequest), kRequestStepsLeft) > 0;
}

const Frozen* LastFrost(int target, const void* agent, int now) {
    const auto it = std::find_if(g_frozen.begin(), g_frozen.end(), [&](const Frozen& f) {
        return f.target == target && f.agent == agent && now >= f.from && now < f.safeUntil;
    });
    return it == g_frozen.end() ? nullptr : &*it;
}

void Remember(const Frozen& frost) {
    std::erase_if(g_frozen, [&](const Frozen& f) {
        return f.target == frost.target || frost.from < f.from || frost.from >= f.safeUntil;
    });
    g_frozen.push_back(frost);
}

int __fastcall WeaponEffectDetour(void* self, void* /*edx*/, int source, int target, int effect, int strength, int more,
                                  int rest) {
    const auto original = [&] { return g_weaponEffect(self, source, target, effect, strength, more, rest); };
    if (effect != kFrostEffect) return original();
    void* const agent = Agent(target);
    const void* stats = agent ? Read<const void*>(agent, kAgentStats) : nullptr;
    if (!stats || !*g_game.clock || !*g_game.effects) return original();
    constexpr int kDone = 1;  // the game's answer for frost, whether it starts or not
    if (Read<std::uint32_t>(agent, kAgentFlags) & kAgentDying) return kDone;

    const int now = **g_game.clock;
    if (g_blow.source != source || g_blow.target != target || g_blow.step != now) {
        const bool frozen = (Read<std::uint32_t>(agent, kAgentFlags2) & kAgentFrozen) || FindEffect(kFrostEffect, target);
        const Frozen* last = LastFrost(target, agent, now);
        g_blow = {source, target, now, !frozen && !last, 0, 0};
        if (g_blow.open) {
            g_blow.roll = std::uniform_int_distribution<int>(0, kSureFrost - 1)(g_dice);
        } else if (frozen) {
            log::Debug("Frost blow: agent {}, strength {}, step {}: already frozen", target, strength, now);
        } else {
            log::Debug("Frost blow: agent {}, strength {}, step {}: safe for {} more steps", target, strength, now,
                       last->safeUntil - now);
        }
    }
    if (!g_blow.open) return kDone;

    const int resistance = Read<int>(stats, kStatsSpiritResistance);
    const FrostOdds odds = FrostOfBlow(strength, resistance);
    const bool hit = g_blow.roll < odds.chance;
    log::Debug("Frost blow: agent {}, strength {}, step {}, spirit resistance {}: roll {:.1f} of 100, needs less than {:.1f}: {}",
               target, strength, now, resistance, g_blow.roll * 100.0 / kSureFrost, odds.chance * 100.0 / kSureFrost,
               hit ? "freezes" : "nothing");
    if (!hit || odds.steps <= g_blow.steps) return kDone;  // an equal or stronger charm of this blow has done it

    void* frost = FindEffect(kFrostEffect, target);
    if (!frost) {
        original();
        frost = FindEffect(kFrostEffect, target);
    }
    if (!frost) {
        log::Debug("Frost blow: agent {}: the game did not start the frost", target);
        return kDone;
    }
    // Lengths of our own, whatever the game has taken from its table.
    EffectParts parts = kFrostParts;
    parts.ice = odds.steps - parts.before - parts.onset - parts.tail;
    Write(frost, kEffectParts, parts);
    Write(frost, kEffectLength, odds.steps);
    Write(Read<void*>(frost, kEffectRequest), kRequestStepsLeft, odds.steps);
    g_blow.steps = odds.steps;
    const int thaw = now + odds.steps;
    const bool named = HasName(target);
    const int safe = SafeSteps(odds.steps, named);
    Remember({target, agent, now, thaw, thaw + safe});
    log::Debug("Frost blow: agent {} ({}): frozen for {} steps, then safe for {}", target, named ? "own name" : "no own name",
               odds.steps, safe);
    return kDone;
}

// The agent an effect is on, or -1.
int TargetOf(const void* effect) {
    const auto* aim = Read<const std::uint8_t*>(effect, kEffectTargets);
    return aim && (Read<std::uint32_t>(aim, kTargetFlags) & kTargetIsAgent) ? Read<int>(aim, kTargetAgent) : -1;
}

// The game has taken the frozen mark away with one effect, while another one still holds the agent.
void KeepFrozen(void* agent, int target, const char* by) {
    if (Read<std::uint32_t>(agent, kAgentFlags) & kAgentDying) return;
    Write(agent, kAgentFlags2, Read<std::uint32_t>(agent, kAgentFlags2) | kAgentFrozen);
    log::Debug("Frost: agent {} stays frozen by the {}", target, by);
}

void __cdecl FrostEndDetour(void* effect) {
    const int target = TargetOf(effect);
    void* const agent = Agent(target);
    g_frostEnd(effect);
    if (!agent) return;
    const int now = *g_game.clock ? **g_game.clock : 0;
    if (const Frozen* last = LastFrost(target, agent, now)) {
        log::Debug("Frost: agent {} thaws after {} steps, step {}", target, now - last->from, now);
    }
    if (HeldBySpell(target)) KeepFrozen(agent, target, "Freeze spell");
}

void __cdecl SpellEndDetour(void* effect) {
    const int target = TargetOf(effect);
    void* const agent = Agent(target);
    g_spellEnd(effect);
    if (agent && HeldByFrost(target)) KeepFrozen(agent, target, "frost");
}

}  // namespace

FrostOdds FrostOfBlow(int strength, int spiritResistance) {
    const auto above = std::find_if(std::begin(kGrades), std::end(kGrades), [&](const Grade& g) { return g.strength > strength; });
    const Grade& grade = above == std::begin(kGrades) ? *above : *std::prev(above);
    const int share = 200 - std::clamp(spiritResistance, 0, 100);  // of 200: half of the resistance counts
    return {grade.percent * share, (grade.steps * share + 100) / 200};
}

int SafeSteps(int frozenSteps, bool hasName) { return (frozenSteps * (hasName ? kSafeNamed : kSafeOthers) + 50) / 100; }

void SeedFrost(std::uint32_t seed) { g_dice.seed(seed); }

bool InstallFrostWeaponsAt(const FrostGame& game) {
    g_game = game;
    g_blow = {};
    g_frozen.clear();
    const bool end = hooks::CreateRaw("FrostEnd", game.frostEnd, reinterpret_cast<void*>(&FrostEndDetour),
                                      reinterpret_cast<void**>(&g_frostEnd));
    const bool spell = end && hooks::CreateRaw("FreezeSpellEnd", game.spellEnd, reinterpret_cast<void*>(&SpellEndDetour),
                                               reinterpret_cast<void**>(&g_spellEnd));
    const bool blow = spell && hooks::CreateRaw("WeaponEffect", game.weaponEffect, reinterpret_cast<void*>(&WeaponEffectDetour),
                                              reinterpret_cast<void**>(&g_weaponEffect));
    if (blow && hooks::EnableGroup({"FrostEnd", "FreezeSpellEnd", "WeaponEffect"})) return true;
    if (blow) hooks::Remove("WeaponEffect");
    if (spell) hooks::Remove("FreezeSpellEnd");
    if (end) hooks::Remove("FrostEnd");
    return false;
}

bool InstallFrostWeapons() {
    if (!config::GetString("Fixes", "FrostResistance", "").empty()) {
        log::Info("[Fixes] FrostResistance of older versions is no longer read; frost of weapons: [Fixes] FrostWeapons");
    }
    if (!config::GetBool("Fixes", "FrostWeapons", true)) {
        log::Info("Frost weapons: as in the original, every blow freezes ([Fixes] FrostWeapons=0)");
        return false;
    }
    const std::uintptr_t blow = game::Resolve({"WeaponEffect", kWeaponEffectPattern, 0, kWeaponEffectRva});
    const std::uintptr_t end = game::Resolve({"FrostEnd", kFrostEndPattern, 0, kFrostEndRva});
    const std::uintptr_t spell = game::Resolve({"FreezeSpellEnd", kSpellEndPattern, 0, kSpellEndRva});
    const std::uintptr_t clock = game::Resolve({"WorldClock", kWorldClockPattern, 0, kWorldClockRva});
    if (blow && end && spell && clock) {
        SeedFrost(static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (InstallFrostWeaponsAt({reinterpret_cast<void*>(blow), reinterpret_cast<void*>(end), reinterpret_cast<void*>(spell),
                                   Operand<const void* const*>(blow + kWeaponEffectManagerOperand),
                                   Operand<void* const*>(end + kFrostEndAgentsOperand),
                                   Operand<const int* const*>(clock + kWorldClockOperand)})) {
            log::Info("Frost weapons: freeze by luck, stronger frost more often and longer ([Fixes] FrostWeapons=1)");
            return true;
        }
    }
    log::Warn("Frost weapons: game code not found - as in the original, every blow freezes");
    return false;
}

}  // namespace ddmod::features
