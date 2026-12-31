#include "features/skillsteps.h"

#include <array>
#include <cstring>
#include <string>
#include <vector>

#include <windows.h>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/pattern.h"
#include "core/scanner.h"
#include "features/itemskills.h"
#include "features/sight.h"

namespace ddmod::features {
namespace {

using StepFn = void(__thiscall*)(void* skill, int points);
using DetourFn = void(__fastcall*)(void* skill, void* edx, int points);

std::array<StepMethod, kStepMethods> g_methods;
std::array<StepFn, kStepMethods> g_originals{};

template <typename T>
T Read(const void* object, std::size_t offset) {
    T value{};
    std::memcpy(&value, static_cast<const std::uint8_t*>(object) + offset, sizeof(value));
    return value;
}

// The way the method itself takes to the hero.
void* HeroStats(const StepMethod& method) {
    const void* view = *method.view;
    const void* table = *method.agents;
    if (!view || !table) return nullptr;
    const auto* const* player = Read<const int* const*>(view, kViewHeroField);
    void* const* agents = Read<void* const*>(table, kAgentListField);
    if (!player || !*player || !agents) return nullptr;
    const void* hero = agents[**player];
    return hero ? Read<void*>(hero, kAgentStatsField) : nullptr;
}

template <std::size_t N>
void __fastcall StepDetour(void* skill, void* /*edx*/, int points) {
    const StepMethod& method = g_methods[N];
    const int step = Read<int>(skill, kSkillValueField) / kPointsPerStep;
    void* stats = points == -kPointsPerStep && step >= 0 && step < kSkillSteps ? HeroStats(method) : nullptr;
    if (!stats) {
        g_originals[N](skill, points);
        return;
    }
    BaseStats values = ReadBaseStats(stats);
    g_originals[N](skill, points);
    const int* table = *method.table;
    if (!table) return;
    const BaseStats game = ReadBaseStats(stats);
    if (method.resistances) {
        for (std::size_t i = 1; i < values.size(); ++i) values[i] -= table[step];
    } else {
        values[0] -= table[step];
    }
    if (values == game) return;
    WriteBaseStats(stats, values);
    log::Debug("Item skill removed, {}: base {} (the game: {})", method.skill, values[method.resistances ? 1 : 0],
               game[method.resistances ? 1 : 0]);
}

constexpr std::array<DetourFn, kStepMethods> kDetours{&StepDetour<0>, &StepDetour<1>, &StepDetour<2>};

// Whether the operand at `at` points at this text in the EXE.
bool Names(std::uintptr_t at, std::string_view text) {
    const auto address = scanner::ReadU32(at);
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(address)), &info, sizeof(info)) ||
        info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
        return false;
    }
    const auto end = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    if (end - address <= text.size()) return false;
    const char* found = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(address));
    return std::string_view(found, text.size()) == text && found[text.size()] == 0;
}

struct Wanted {
    const char* skill;
    std::string_view pattern;
    const StepOperands& operands;
    std::string_view table;
    bool resistances;
};
constexpr Wanted kWanted[] = {
    {"Elven Sight", kSightStepPattern, kSightStepOperands, kElvenSightTable, false},
    {"Ranger sight", kSightStepPattern, kSightStepOperands, kRangerSightTable, false},
    {"Antimagic", kResistanceStepPattern, kResistanceStepOperands, kAntimagicTable, true},
};

}  // namespace

bool InstallSkillStepFixAt(std::span<const StepMethod> methods) {
    if (methods.empty() || methods.size() > kStepMethods) return false;
    bool good = true;
    for (std::size_t i = 0; i < methods.size(); ++i) {
        g_methods[i] = methods[i];
        const std::string name = std::string("SkillStep ") + methods[i].skill;
        good = hooks::CreateRaw(name, methods[i].method, reinterpret_cast<void*>(kDetours[i]),
                                reinterpret_cast<void**>(&g_originals[i])) &&
               hooks::Enable(name) && good;
    }
    return good;
}

bool InstallSkillStepFix() {
    if (!config::GetBool("Fixes", "ItemSkillRemoval", true)) {
        log::Info("Item skill removal: as in the original ([Fixes] ItemSkillRemoval=0)");
        return false;
    }
    const HMODULE exe = GetModuleHandleW(nullptr);
    std::vector<StepMethod> methods;
    for (const Wanted& wanted : kWanted) {
        const auto pattern = pattern::Parse(wanted.pattern);
        std::uintptr_t found = 0;
        int count = 0;
        for (const std::uintptr_t match : scanner::FindAll(exe, *pattern, scanner::Area::Code)) {
            if (!Names(match + wanted.operands.tableName, wanted.table)) continue;
            found = match;
            ++count;
        }
        if (count != 1) {
            log::Warn("Item skill removal, {}: game code not found - as in the original", wanted.skill);
            continue;
        }
        const auto global = [&](std::size_t operand) {
            return static_cast<std::uintptr_t>(scanner::ReadU32(found + operand));
        };
        methods.push_back({reinterpret_cast<void*>(found), wanted.skill, wanted.resistances,
                           reinterpret_cast<void* const*>(global(wanted.operands.view)),
                           reinterpret_cast<void* const*>(global(wanted.operands.agents)),
                           reinterpret_cast<const int* const*>(global(wanted.operands.table))});
    }
    if (methods.empty()) return false;
    if (!InstallSkillStepFixAt(methods)) {
        log::Warn("Item skill removal: not every skill could be changed (hook errors above) - those are as in the original");
        return false;
    }
    log::Info("Item skill removal: an item takes back what it gave, {} of {} skills ([Fixes] ItemSkillRemoval=1)",
              methods.size(), kStepMethods);
    return true;
}

}  // namespace ddmod::features
