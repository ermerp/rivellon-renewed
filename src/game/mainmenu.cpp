#include "game/mainmenu.h"

#include <atomic>
#include <cstring>

#include <windows.h>

#include "core/imports.h"
#include "core/log.h"
#include "game/exe.h"

namespace ddmod::game {

namespace {

const std::uint8_t* const* g_menu = nullptr;
std::atomic<bool> g_begun{false};

constexpr const char* kStoryLoad = "?Load@COsiris@@QAE_NPBD@Z";
using LoadFn = bool(__fastcall*)(void* osiris, void* edx, const char* path);
LoadFn g_load = nullptr;

bool __fastcall LoadDetour(void* osiris, void* edx, const char* path) {
    g_begun.store(true, std::memory_order_relaxed);
    return g_load(osiris, edx, path);
}

}  // namespace

bool InstallMainMenuWatchAt(const std::uint8_t* const* menu, void* module, const char* loadName) {
    g_begun.store(false);
    g_menu = nullptr;
    if (!menu || !module ||
        !imports::Redirect(static_cast<HMODULE>(module), loadName, reinterpret_cast<void*>(&LoadDetour), reinterpret_cast<void**>(&g_load))) {
        return false;
    }
    g_menu = menu;
    return true;
}

bool InstallMainMenuWatch() {
    const std::uint8_t* const* menu = nullptr;
    if (const std::uintptr_t place = Resolve({"FullScreenOpen", kFullScreenOpenPattern, 0, kFullScreenOpenRva})) {
        std::memcpy(&menu, reinterpret_cast<const void*>(place + kMainMenuOperand), sizeof(menu));
    }
    if (InstallMainMenuWatchAt(menu, GetModuleHandleW(nullptr), kStoryLoad)) return true;
    log::Warn("Main menu: not found - the banner goes by time, no buttons beside it");
    return false;
}

bool MainMenuKnown() { return g_menu != nullptr; }

bool MainMenuOpen() { return g_menu && *g_menu && (*g_menu)[kMainMenuOpenOffset] != 0; }

bool GameBegun() { return g_begun.load(std::memory_order_relaxed); }

}  // namespace ddmod::game
