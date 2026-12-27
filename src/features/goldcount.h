#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: when the story takes a part of a stack of gold (the fee of the Merchants Guild), the game does not count the
// hero's gold again; the status window and trade go on with the old number until gold comes or goes or a save is
// loaded (docs/re/inventory-window.md).

// Takes an item, or an amount of a stack, out of an inventory (__thiscall; request, ?; 8 bytes of arguments).
inline constexpr std::string_view kRemoveItemPattern =
    "83 EC 08 53 55 56 8B 74 24 18 57 8B F9 8B 4F 28 33 C0 89 81 D8 04 00 00 8B 5E 08 83 CD FF";
inline constexpr std::uint32_t kRemoveItemRva = 0x107870;
inline constexpr std::size_t kRemoveAgentTableLoad = 0x2F;  // "mov ecx, [agent table]", 8B 0D
// Counts the gold of an inventory and keeps the sum (__thiscall on the agent's equipment object).
inline constexpr std::string_view kCountGoldPattern =
    "53 56 8B D9 8B 03 8B 4B 04 33 F6 89 73 08 8B 15 ?? ?? ?? ?? 8B 0C 8A 57 50 E8";
inline constexpr std::uint32_t kCountGoldRva = 0x1C380;

// Agent table: the list of agents (pointers, some empty) and its length.
inline constexpr std::size_t kGoldAgentListField = 0x0C;
inline constexpr std::size_t kGoldAgentCountField = 0x10;
// Agent: its equipment object, the number of its inventory and of the pool that inventory lies in.
inline constexpr std::size_t kGoldEquipmentField = 0x23C;
inline constexpr std::size_t kGoldInventoryField = 0x240;
inline constexpr std::size_t kGoldPoolField = 0x244;

struct RemoveRequest {
    int inventory;
    int place;
    int agent;
    int pool;
    int receiverPlace;
    int amount;  // -1 = the whole item
};

struct GoldCountTargets {
    void* removeItem = nullptr;
    void* countGold = nullptr;
    void* const* agentTable = nullptr;
};
bool InstallGoldCountFixAt(const GoldCountTargets& targets);

// Applies [Fixes] GoldAfterPayment (1 = on, default).
bool InstallGoldCountFix();

}  // namespace ddmod::features
