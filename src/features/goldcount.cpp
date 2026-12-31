#include "features/goldcount.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using RemoveItemFn = void(__thiscall*)(void* manager, const RemoveRequest* request, int more);
using CountGoldFn = int(__thiscall*)(void* equipment);

RemoveItemFn g_removeItem = nullptr;
CountGoldFn g_countGold = nullptr;
void* const* g_agentTable = nullptr;

template <typename T>
T Read(const void* object, std::size_t offset) {
    T value;
    std::memcpy(&value, static_cast<const std::uint8_t*>(object) + offset, sizeof(value));
    return value;
}

// The equipment object of the agent this inventory belongs to; nullptr for a chest and the like.
void* OwnersEquipment(int inventory, int pool) {
    const void* table = *g_agentTable;
    if (!table) return nullptr;
    const auto* agents = Read<void* const*>(table, kGoldAgentListField);
    const int count = Read<int>(table, kGoldAgentCountField);
    for (int i = 0; agents && i < count; ++i) {
        const void* agent = agents[i];
        if (agent && Read<int>(agent, kGoldInventoryField) == inventory && Read<int>(agent, kGoldPoolField) == pool) {
            return Read<void*>(agent, kGoldEquipmentField);
        }
    }
    return nullptr;
}

void __fastcall RemoveItemDetour(void* manager, void* /*edx*/, const RemoveRequest* request, int more) {
    const RemoveRequest asked = *request;
    g_removeItem(manager, request, more);
    if (asked.amount == -1) return;  // whole items are counted by the game
    if (void* equipment = OwnersEquipment(asked.inventory, asked.pool)) g_countGold(equipment);
}

}  // namespace

bool InstallGoldCountFixAt(const GoldCountTargets& targets) {
    if (!targets.removeItem || !targets.countGold || !targets.agentTable) return false;
    g_countGold = reinterpret_cast<CountGoldFn>(targets.countGold);
    g_agentTable = targets.agentTable;
    return hooks::CreateRaw("RemoveItem", targets.removeItem, reinterpret_cast<void*>(&RemoveItemDetour),
                            reinterpret_cast<void**>(&g_removeItem)) &&
           hooks::Enable("RemoveItem");
}

bool InstallGoldCountFix() {
    if (!config::GetBool("Fixes", "GoldAfterPayment", true)) {
        log::Info("Gold after a payment: as in the original ([Fixes] GoldAfterPayment=0)");
        return false;
    }
    GoldCountTargets targets;
    targets.removeItem = reinterpret_cast<void*>(game::Resolve({"RemoveItem", kRemoveItemPattern, 0, kRemoveItemRva}));
    targets.countGold = reinterpret_cast<void*>(game::Resolve({"CountGold", kCountGoldPattern, 0, kCountGoldRva}));
    if (targets.removeItem && Read<std::uint16_t>(targets.removeItem, kRemoveAgentTableLoad) == 0x0D8B) {
        targets.agentTable = Read<void* const*>(targets.removeItem, kRemoveAgentTableLoad + 2);
    }
    if (!InstallGoldCountFixAt(targets)) {
        log::Warn("Gold after a payment: game code not found - as in the original");
        return false;
    }
    log::Info("Gold after a payment: counted again at once ([Fixes] GoldAfterPayment=1)");
    return true;
}

}  // namespace ddmod::features
