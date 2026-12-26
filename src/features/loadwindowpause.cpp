#include "features/loadwindowpause.h"

#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/scanner.h"
#include "features/pauselog.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using CreateFn = void*(__thiscall*)(void* window, int mode);
using WindowFn = void(__thiscall*)(void* window);

CreateFn g_create = nullptr;
WindowFn g_destroy = nullptr;
WindowFn g_clearPause = nullptr;
void* const* g_clock = nullptr;
const void* g_openedUnpaused = nullptr;  // the window that opened while there was no pause (game thread only)

bool Paused() {
    if (!*g_clock) return false;
    int pause = 0;
    std::memcpy(&pause, static_cast<const std::uint8_t*>(*g_clock) + kClockPauseField, sizeof(pause));
    return pause != 0;
}

void* __fastcall CreateDetour(void* window, void* /*edx*/, int mode) {
    g_openedUnpaused = Paused() ? nullptr : window;
    return g_create(window, mode);
}

void __fastcall DestroyDetour(void* window, void* /*edx*/) {
    const bool unpaused = window == g_openedUnpaused;
    g_destroy(window);
    if (!unpaused) return;
    g_openedUnpaused = nullptr;
    if (!Paused()) return;
    g_clearPause(*g_clock);
    log::Debug("Load window: closed, its pause ended");
}

}  // namespace

bool InstallLoadWindowPauseFixAt(void* create, void* destroy, void* clearPause, void* const* clock) {
    if (!create || !destroy || !clearPause || !clock) return false;
    g_clearPause = reinterpret_cast<WindowFn>(clearPause);
    g_clock = clock;
    g_openedUnpaused = nullptr;
    // The destructor first: without the constructor's hook it changes nothing.
    return hooks::CreateRaw("DiscPlateDestroy", destroy, reinterpret_cast<void*>(&DestroyDetour),
                            reinterpret_cast<void**>(&g_destroy)) &&
           hooks::CreateRaw("DiscPlateCreate", create, reinterpret_cast<void*>(&CreateDetour),
                            reinterpret_cast<void**>(&g_create)) &&
           hooks::Enable("DiscPlateDestroy") && hooks::Enable("DiscPlateCreate");
}

bool InstallLoadWindowPauseFix() {
    if (!config::GetBool("Fixes", "LoadWindowPause", true)) {
        log::Info("Load window: as in the original ([Fixes] LoadWindowPause=0)");
        return false;
    }
    const std::uintptr_t create = game::Resolve({"DiscPlateCreate", kDiscPlateCreatePattern, 0, kDiscPlateCreateRva});
    const std::uintptr_t pause = game::Resolve({"DiscPlatePause", kDiscPlatePausePattern, 0, kDiscPlatePauseRva});
    const std::uintptr_t clear = game::Resolve({"ClearPause", kClearPausePattern, 0, kClearPauseRva});
    const std::uintptr_t destroy = pause ? pause - kDiscPlatePauseOffset : 0;
    if (!create || !destroy || !clear ||
        scanner::ReadU32(create + kDiscPlateCreateVtableOperand) != scanner::ReadU32(destroy + kDiscPlateDestroyVtableOperand)) {
        log::Warn("Load window: game code not found - as in the original");
        return false;
    }
    if (!InstallLoadWindowPauseFixAt(reinterpret_cast<void*>(create), reinterpret_cast<void*>(destroy),
                                     reinterpret_cast<void*>(clear),
                                     reinterpret_cast<void* const*>(scanner::ReadU32(pause + kDiscPlateClockOperand)))) {
        log::Warn("Load window: could not be fixed - as in the original");
        return false;
    }
    log::Info("Load window: closing it in the menu no longer pauses the next game ([Fixes] LoadWindowPause=1)");
    return true;
}

}  // namespace ddmod::features
