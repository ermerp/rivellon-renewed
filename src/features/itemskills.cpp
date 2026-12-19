#include "features/itemskills.h"

#include <cstring>
#include <format>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "features/sight.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

// Both take no arguments besides `this`.
using MethodFn = void(__thiscall*)(void* self);

MethodFn g_reequip = nullptr;
MethodFn g_fillSlots = nullptr;

// Set between the re-equip and the slot fill of one load (game thread only).
struct Loading {
    void* stats = nullptr;
    void* equipment = nullptr;
    std::array<bool, kItemSlots> empty{};  // slots without an item after the re-equip
    BaseStats saved{};
};
Loading g_loading;

template <typename T>
T* Field(void* object, std::size_t offset) {
    return reinterpret_cast<T*>(static_cast<std::uint8_t*>(object) + offset);
}

void* HeroOf(void* agentTable) {
    void** agents = agentTable ? *Field<void**>(agentTable, kAgentListField) : nullptr;
    return agents ? agents[0] : nullptr;
}

std::string Text(const BaseStats& v) {
    return std::format("sight {}, resistances {}/{}/{}/{}", v[0], v[1], v[2], v[3], v[4]);
}

void __fastcall ReequipDetour(void* agentTable, void* /*edx*/) {
    g_loading = {};
    void* hero = HeroOf(agentTable);
    void* stats = hero ? *Field<void*>(hero, kAgentStatsField) : nullptr;
    if (!stats) {
        g_reequip(agentTable);
        return;
    }
    const BaseStats saved = ReadBaseStats(stats);
    g_reequip(agentTable);
    const BaseStats now = ReadBaseStats(stats);
    if (now != saved) {
        WriteBaseStats(stats, saved);
        log::Info("Item skills: base stats as saved ({}) - the game's loading made them {}", Text(saved), Text(now));
    }
    void* equipment = *Field<void*>(hero, kAgentEquipmentField);
    if (!equipment) return;
    g_loading.stats = stats;
    g_loading.equipment = equipment;
    g_loading.saved = saved;
    void** items = Field<void*>(stats, kSlotItemField);
    for (std::size_t slot = 0; slot < kItemSlots; ++slot) g_loading.empty[slot] = items[slot] == nullptr;
}

void __fastcall FillSlotsDetour(void* equipment, void* /*edx*/) {
    g_fillSlots(equipment);
    if (!g_loading.stats || equipment != g_loading.equipment) return;
    const Loading loading = g_loading;
    g_loading = {};
    void** items = Field<void*>(loading.stats, kSlotItemField);
    int* notApplied = Field<int>(loading.stats, kSlotNotAppliedField);
    int refused = 0;
    for (std::size_t slot = 0; slot < kItemSlots; ++slot) {
        if (!loading.empty[slot] || !items[slot]) continue;
        notApplied[slot] = 1;
        ++refused;
    }
    if (refused == 0) return;
    // Grants the skills of the usable ones now; the game recomputes once more right after this.
    (*static_cast<MethodFn**>(loading.stats))[kRecomputeSlot](loading.stats);
    WriteBaseStats(loading.stats, loading.saved);
    log::Info("Item skills: {} worn item(s) not put on again while loading - marked as the game does when putting on",
              refused);
}

}  // namespace

BaseStats ReadBaseStats(const void* stats) {
    const auto* bytes = static_cast<const std::uint8_t*>(stats);
    BaseStats values{};
    std::memcpy(&values[0], bytes + kBaseSightField, sizeof(int));
    std::memcpy(&values[1], bytes + kBaseResistancesField, 4 * sizeof(int));
    return values;
}

void WriteBaseStats(void* stats, const BaseStats& values) {
    auto* bytes = static_cast<std::uint8_t*>(stats);
    std::memcpy(bytes + kBaseSightField, &values[0], sizeof(int));
    std::memcpy(bytes + kBaseResistancesField, &values[1], 4 * sizeof(int));
}

bool InstallItemSkillFixAt(void* reequip, void* fillSlots) {
    g_loading = {};
    return hooks::CreateRaw("ReequipAfterLoad", reequip, reinterpret_cast<void*>(&ReequipDetour),
                            reinterpret_cast<void**>(&g_reequip)) &&
           hooks::CreateRaw("FillItemSlots", fillSlots, reinterpret_cast<void*>(&FillSlotsDetour),
                            reinterpret_cast<void**>(&g_fillSlots)) &&
           hooks::Enable("ReequipAfterLoad") && hooks::Enable("FillItemSlots");
}

bool InstallItemSkillFix() {
    if (!config::GetBool("Fixes", "ItemSkills", true)) {
        log::Info("Item skills: loading as in the original ([Fixes] ItemSkills=0)");
        return false;
    }
    const std::uintptr_t reequip = game::Resolve({"ReequipAfterLoad", kReequipPattern, 0, kReequipRva});
    const std::uintptr_t fill = game::Resolve({"FillItemSlots", kFillSlotsPattern, 0, kFillSlotsRva});
    if (!reequip || !fill ||
        !InstallItemSkillFixAt(reinterpret_cast<void*>(reequip), reinterpret_cast<void*>(fill))) {
        log::Warn("Item skills: game code not found - loading as in the original");
        return false;
    }
    log::Info("Item skills: loading keeps the hero's base stats ([Fixes] ItemSkills=1)");
    return true;
}

}  // namespace ddmod::features
