#include "skills.h"

#include <cstdint>
#include <sstream>
#include <vector>

#include "core/log.h"

namespace probe {
namespace {

using namespace ddmod;

// Fixed addresses of div.exe 1.0062A, checked by the probe before it starts.
constexpr std::uint32_t kSkillManager = 0x7467FC;  // global: list of skills at +4, their number at +8
constexpr std::uint32_t kAgentManager = 0x658D50;
constexpr std::uint32_t kLearnStep = 0x5440C0;     // __thiscall(manager, skill, 1 = the hero's own points too)

std::uint32_t U32(std::uint32_t at) { return *reinterpret_cast<const std::uint32_t*>(at); }

std::vector<std::uint32_t> g_types;  // item types with skills

std::uint32_t FindSkill(std::uint32_t id) {
    const std::uint32_t manager = U32(kSkillManager);
    for (std::uint32_t i = 0; manager && i < U32(manager + 8); ++i) {
        const std::uint32_t skill = U32(U32(manager + 4) + 4 * i);
        if (U32(skill + 0x2C) == id) return skill;
    }
    return 0;
}

void Show(const char* what, std::uint32_t skill) {
    const std::uint32_t name = U32(skill + 4);
    log::Info("SKILL  {} {} \"{}\": learned {}, value {}, own points {}", what, U32(skill + 0x2C),
              name ? reinterpret_cast<const char*>(name) : "", U32(skill + 0x34), static_cast<int>(U32(skill + 0x20)),
              static_cast<int>(U32(skill + 0x4C)));
}

void Worn() {
    g_types.clear();
    const std::uint32_t hero = U32(U32(U32(kAgentManager) + 0xC));
    const std::uint32_t stats = hero ? U32(hero + 0x2C) : 0;
    for (std::uint32_t slot = 0; stats && slot < 11; ++slot) {
        const std::uint32_t item = U32(stats + 0xF0 + 4 * slot);
        const std::uint32_t type = item ? U32(item + 0x84) : 0;
        if (!type) continue;
        std::string skills;
        for (std::uint32_t at = U32(type + 0x24); at < U32(type + 0x28); at += 4) skills += " " + std::to_string(U32(U32(at)));
        log::Info("SKILL  slot {}: type {:08X}, generated {}, not applied {}, skills{}", slot, type, U32(type + 0x168),
                  U32(stats + 0xC4 + 4 * slot), skills.empty() ? " none" : skills);
        if (!skills.empty()) g_types.push_back(type);
    }
}

void Swap(std::uint32_t from, std::uint32_t to) {
    for (const std::uint32_t type : g_types) {
        for (std::uint32_t at = U32(type + 0x24); at < U32(type + 0x28); at += 4) {
            if (U32(U32(at)) != from) continue;
            *reinterpret_cast<std::uint32_t*>(U32(at)) = to;
            log::Info("SKILL  type {:08X}: skill {} -> {}", type, from, to);
        }
    }
}

}  // namespace

bool SkillCommand(const std::string& verb, const std::string& arguments) {
    if (verb != "skill") return false;
    std::istringstream in(arguments);
    std::string what;
    std::uint32_t first = 0, second = 0;
    in >> what >> first >> second;
    const std::uint32_t skill = first ? FindSkill(first) : 0;
    if (what == "worn") {
        Worn();
    } else if (what == "swap" && first && second) {
        Swap(first, second);
    } else if (what == "show" && skill) {
        Show("show", skill);
    } else if (what == "learn" && skill) {
        using LearnFn = void(__thiscall*)(std::uint32_t, std::uint32_t, int);
        reinterpret_cast<LearnFn>(kLearnStep)(U32(kSkillManager), skill, 1);
        Show("learn", skill);
    } else {
        log::Warn("CMD    skill: not understood:{}", arguments);
    }
    return true;
}

}  // namespace probe
