#include "features/taskbar.h"

#include <shobjidl.h>

#include <thread>

#include "core/log.h"

namespace ddmod::features {
namespace {

bool FillsScreen(HWND window) {
    RECT r{};
    MONITORINFO monitor{sizeof(monitor)};
    if (IsIconic(window) || (GetWindowLongPtrA(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) return false;
    if (!GetWindowRect(window, &r) || !GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return false;
    const RECT& m = monitor.rcMonitor;
    return r.left <= m.left && r.top <= m.top && r.right >= m.right && r.bottom >= m.bottom;
}

// Whether a taskbar shows where the game window is. An auto-hidden one is outside the screen.
bool TaskbarOnTop(HWND window) {
    RECT game{};
    GetWindowRect(window, &game);
    for (const wchar_t* name : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}) {
        for (HWND bar = FindWindowExW(nullptr, nullptr, name, nullptr); bar; bar = FindWindowExW(nullptr, bar, name, nullptr)) {
            RECT r{};
            if (!IsWindowVisible(bar) || !GetWindowRect(bar, &r)) continue;
            const POINT middle{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
            if (PtInRect(&game, middle) && GetAncestor(WindowFromPoint(middle), GA_ROOT) == bar) return true;
        }
    }
    return false;
}

void LowerTaskbar(HWND window) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return;
    ITaskbarList2* bar = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&bar)))) {
        if (SUCCEEDED(bar->HrInit())) {
            // Windows may still be busy with the window: asked again until the taskbar is gone.
            for (const DWORD wait : {100, 200, 400, 800}) {
                Sleep(wait);
                if (GetForegroundWindow() != window || !FillsScreen(window)) break;
                if (!TaskbarOnTop(window)) continue;
                bar->MarkFullscreenWindow(window, FALSE);
                const HRESULT result = bar->MarkFullscreenWindow(window, TRUE);
                log::Debug("Return to the window: taskbar on top, asked Windows to lower it ({:08X})", static_cast<unsigned>(result));
            }
        }
        bar->Release();
    }
    CoUninitialize();
    log::Debug("Return to the window: taskbar on top: {}", TaskbarOnTop(window) ? "yes" : "no");
}

}  // namespace

bool ReturnsFromMinimized(WPARAM wParam, bool& minimized) {
    if (HIWORD(wParam) != 0) {
        minimized = true;
        return false;
    }
    if (LOWORD(wParam) == WA_INACTIVE || !minimized) return false;
    minimized = false;
    return true;
}

void TaskbarOnActivate(HWND window, WPARAM wParam) {
    static bool minimized = false;
    if (!ReturnsFromMinimized(wParam, minimized)) return;
    try {
        std::thread(&LowerTaskbar, window).detach();
    } catch (const std::exception&) {
        log::Warn("Return to the window: no thread for the taskbar");
    }
}

}  // namespace ddmod::features
