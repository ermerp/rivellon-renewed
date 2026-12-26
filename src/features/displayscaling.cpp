#include "features/displayscaling.h"

#include <windows.h>

#include "core/config.h"
#include "core/log.h"

namespace ddmod::features {

DpiAwareness DeclareDpiAware() {
    const HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return DpiAwareness::Failed;
    // Looked up at run time: Windows 10 1703 and later. -4 and -3 are the documented values of
    // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 and _PER_MONITOR_AWARE.
    using SetContext = BOOL(WINAPI*)(HANDLE);
    if (const auto set = reinterpret_cast<SetContext>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"))) {
        for (const INT_PTR context : {-4, -3}) {
            if (set(reinterpret_cast<HANDLE>(context))) return DpiAwareness::PerMonitor;
            if (GetLastError() == ERROR_ACCESS_DENIED) return DpiAwareness::AlreadySet;
        }
    }
    return SetProcessDPIAware() ? DpiAwareness::System : DpiAwareness::Failed;
}

void ApplyDisplayScaling(bool wine) {
    if (wine) return;
    if (!config::GetBool("Display", "DpiAware", true)) {
        log::Info("Display scaling: left to Windows ([Display] DpiAware=0)");
        return;
    }
    switch (DeclareDpiAware()) {
        case DpiAwareness::PerMonitor:
            log::Info("Display scaling: the game gets the screen's real pixels ([Display] DpiAware=1)");
            break;
        case DpiAwareness::System:
            log::Info("Display scaling: the game gets the screen's real pixels, old Windows version ([Display] DpiAware=1)");
            break;
        case DpiAwareness::AlreadySet:
            log::Info("Display scaling: already decided by a compatibility setting of div.exe - left alone");
            break;
        case DpiAwareness::Failed:
            log::Warn("Display scaling: could not be taken over (error {}) - the picture may be blurred above 100 %",
                      GetLastError());
            break;
    }
}

}  // namespace ddmod::features
