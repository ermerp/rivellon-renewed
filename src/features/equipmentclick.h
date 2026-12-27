#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: a left click on an empty slot of the equipment window closed the window, also when an item was dragged there
// and the drag had not caught it (docs/re/inventory-window.md). Now it stays open; a right click still closes it.

// Mouse button released over the equipment window (__thiscall; button, held long before, x, y; 0x10 bytes of
// arguments). Returns 1 if the window has used the click, else 0.
inline constexpr std::string_view kEquipmentClickPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 0C 01 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 08 01 00 00 53 55 56 57 "
    "A1 ?? ?? ?? ?? 33 C4 50 8D 84 24 20 01 00 00 64 A3 00 00 00 00 8B AC 24 3C 01 00 00 8B F9 8B 8F 78 01 00 00";
inline constexpr std::uint32_t kEquipmentClickRva = 0x12A140;

inline constexpr int kEquipmentSlots = 11;
// Fields of the window; those of the slots are arrays of kEquipmentSlots numbers.
inline constexpr std::size_t kEquipmentClosedField = 0x18;  // 1 = the window is about to close
inline constexpr std::size_t kEquipmentSlotXField = 0x34;
inline constexpr std::size_t kEquipmentSlotYField = 0x60;
inline constexpr std::size_t kEquipmentSlotWidthField = 0x8C;
inline constexpr std::size_t kEquipmentSlotHeightField = 0xB8;
inline constexpr std::size_t kEquipmentSlotPictureField = 0xE4;  // -1 = empty

// Does the point lie in a slot with nothing in it?
bool InEmptyEquipmentSlot(const void* window, int x, int y);

bool InstallEquipmentClickFixAt(void* click);

// Applies [Fixes] EquipmentClick (1 = on, default).
bool InstallEquipmentClickFix();

}  // namespace ddmod::features
