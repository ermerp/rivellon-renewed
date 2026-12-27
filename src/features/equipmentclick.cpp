#include "features/equipmentclick.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using ClickFn = void(__thiscall*)(void* window, int button, int raised, int x, int y);
ClickFn g_click = nullptr;

int Field(const void* window, std::size_t offset, int slot = 0) {
    int value = 0;
    std::memcpy(&value, static_cast<const std::uint8_t*>(window) + offset + sizeof(int) * slot, sizeof(value));
    return value;
}

void __fastcall ClickDetour(void* window, void* /*edx*/, int button, int raised, int x, int y) {
    const bool keep = button == 0 && Field(window, kEquipmentClosedField) == 0 && InEmptyEquipmentSlot(window, x, y);
    g_click(window, button, raised, x, y);
    if (!keep || Field(window, kEquipmentClosedField) == 0) return;
    const int open = 0;
    std::memcpy(static_cast<std::uint8_t*>(window) + kEquipmentClosedField, &open, sizeof(open));
    log::Debug("Equipment window: kept open after a click on an empty slot");
}

}  // namespace

bool InEmptyEquipmentSlot(const void* window, int x, int y) {
    for (int slot = 0; slot < kEquipmentSlots; ++slot) {
        const int right = x - Field(window, kEquipmentSlotXField, slot);
        const int down = y - Field(window, kEquipmentSlotYField, slot);
        if (right < 0 || down < 0 || right >= Field(window, kEquipmentSlotWidthField, slot) ||
            down >= Field(window, kEquipmentSlotHeightField, slot)) {
            continue;
        }
        return Field(window, kEquipmentSlotPictureField, slot) == -1;  // the game takes the first slot as well
    }
    return false;
}

bool InstallEquipmentClickFixAt(void* click) {
    return hooks::CreateRaw("EquipmentClick", click, reinterpret_cast<void*>(&ClickDetour),
                            reinterpret_cast<void**>(&g_click)) &&
           hooks::Enable("EquipmentClick");
}

bool InstallEquipmentClickFix() {
    if (!config::GetBool("Fixes", "EquipmentClick", true)) {
        log::Info("Equipment window: closes on an empty slot, as in the original ([Fixes] EquipmentClick=0)");
        return false;
    }
    const std::uintptr_t click = game::Resolve({"EquipmentClick", kEquipmentClickPattern, 0, kEquipmentClickRva});
    if (!click || !InstallEquipmentClickFixAt(reinterpret_cast<void*>(click))) {
        log::Warn("Equipment window: game code not found - as in the original");
        return false;
    }
    log::Info("Equipment window: stays open on a click on an empty slot ([Fixes] EquipmentClick=1)");
    return true;
}

}  // namespace ddmod::features
