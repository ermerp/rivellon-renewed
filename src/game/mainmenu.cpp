#include "game/mainmenu.h"

#include <cstring>

#include "core/log.h"
#include "game/exe.h"

namespace ddmod::game {

namespace {

const std::uint8_t* const* g_menu = nullptr;

}  // namespace

void SetMainMenuPlace(const std::uint8_t* const* menu) { g_menu = menu; }

bool FindMainMenu() {
    const std::uint8_t* const* menu = nullptr;
    if (const std::uintptr_t place = Resolve({"FullScreenOpen", kFullScreenOpenPattern, 0, kFullScreenOpenRva})) {
        std::memcpy(&menu, reinterpret_cast<const void*>(place + kMainMenuOperand), sizeof(menu));
    }
    SetMainMenuPlace(menu);
    if (!menu) log::Warn("Main menu: not found - the banner goes by time, no buttons beside it");
    return menu != nullptr;
}

bool MainMenuKnown() { return g_menu != nullptr; }

bool StartMenuOpen() {
    const std::uint8_t* const menu = g_menu ? *g_menu : nullptr;
    return menu && menu[kMainMenuOpenOffset] != 0 && menu[kMainMenuNoGameOffset] != 0;
}

}  // namespace ddmod::game
