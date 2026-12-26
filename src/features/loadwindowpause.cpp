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
LoadWindowPauseTargets g_targets;
bool g_loadWindow = false;
bool g_saveWindow = false;
const void* g_resumeAfter = nullptr;  // the window whose pause ends when it closes (game thread only)

bool Paused() {
    if (!*g_targets.clock) return false;
    int pause = 0;
    std::memcpy(&pause, static_cast<const std::uint8_t*>(*g_targets.clock) + kClockPauseField, sizeof(pause));
    return pause != 0;
}

void* __fastcall CreateDetour(void* window, void* /*edx*/, int mode) {
    const bool resume = Paused() ? g_saveWindow && *g_targets.ownPause != 0 : g_loadWindow;
    g_resumeAfter = resume ? window : nullptr;
    return g_create(window, mode);
}

void __fastcall DestroyDetour(void* window, void* /*edx*/) {
    const bool resume = window == g_resumeAfter;
    g_destroy(window);
    // The game takes its mark back only after saving. Left over from a cancelled window it would make the
    // player's own pause look like the game's.
    if (g_saveWindow) *g_targets.ownPause = 0;
    if (!resume) return;
    g_resumeAfter = nullptr;
    if (!Paused()) return;
    reinterpret_cast<WindowFn>(g_targets.clearPause)(*g_targets.clock);
    log::Debug("Load/save window: closed, its pause ended");
}

}  // namespace

bool InstallLoadWindowPauseFixAt(const LoadWindowPauseTargets& targets, bool loadWindow, bool saveWindow) {
    if (!targets.create || !targets.destroy || !targets.clearPause || !targets.clock) return false;
    if (saveWindow && !targets.ownPause) return false;
    g_targets = targets;
    g_loadWindow = loadWindow;
    g_saveWindow = saveWindow;
    g_resumeAfter = nullptr;
    // The destructor first: without the constructor's hook it changes nothing.
    return hooks::CreateRaw("DiscPlateDestroy", targets.destroy, reinterpret_cast<void*>(&DestroyDetour),
                            reinterpret_cast<void**>(&g_destroy)) &&
           hooks::CreateRaw("DiscPlateCreate", targets.create, reinterpret_cast<void*>(&CreateDetour),
                            reinterpret_cast<void**>(&g_create)) &&
           hooks::Enable("DiscPlateDestroy") && hooks::Enable("DiscPlateCreate");
}

bool InstallLoadWindowPauseFix() {
    const bool loadWindow = config::GetBool("Fixes", "LoadWindowPause", true);
    bool saveWindow = config::GetBool("Fixes", "SaveWindowPause", true);
    if (!loadWindow) log::Info("Load window: as in the original ([Fixes] LoadWindowPause=0)");
    if (!saveWindow) log::Info("Save window: as in the original ([Fixes] SaveWindowPause=0)");
    if (!loadWindow && !saveWindow) return false;
    const std::uintptr_t create = game::Resolve({"DiscPlateCreate", kDiscPlateCreatePattern, 0, kDiscPlateCreateRva});
    const std::uintptr_t pause = game::Resolve({"DiscPlatePause", kDiscPlatePausePattern, 0, kDiscPlatePauseRva});
    const std::uintptr_t clear = game::Resolve({"ClearPause", kClearPausePattern, 0, kClearPauseRva});
    const std::uintptr_t destroy = pause ? pause - kDiscPlatePauseOffset : 0;
    if (!create || !destroy || !clear ||
        scanner::ReadU32(create + kDiscPlateCreateVtableOperand) != scanner::ReadU32(destroy + kDiscPlateDestroyVtableOperand)) {
        log::Warn("Load and save window: game code not found - as in the original");
        return false;
    }
    LoadWindowPauseTargets targets;
    targets.create = reinterpret_cast<void*>(create);
    targets.destroy = reinterpret_cast<void*>(destroy);
    targets.clearPause = reinterpret_cast<void*>(clear);
    targets.clock = reinterpret_cast<void* const*>(scanner::ReadU32(pause + kDiscPlateClockOperand));
    if (saveWindow) {
        if (const std::uintptr_t own = game::Resolve({"OwnPause", kOwnPausePattern, 0, kOwnPauseRva})) {
            targets.ownPause = reinterpret_cast<int*>(scanner::ReadU32(own + kOwnPauseMarkOperand));
        } else {
            log::Warn("Save window: game code not found - as in the original");
            saveWindow = false;
            if (!loadWindow) return false;
        }
    }
    if (!InstallLoadWindowPauseFixAt(targets, loadWindow, saveWindow)) {
        log::Warn("Load and save window: could not be fixed - as in the original");
        return false;
    }
    if (loadWindow) log::Info("Load window: closing it in a menu leaves no pause ([Fixes] LoadWindowPause=1)");
    if (saveWindow) log::Info("Save window: the game goes on after closing it ([Fixes] SaveWindowPause=1)");
    return true;
}

}  // namespace ddmod::features
