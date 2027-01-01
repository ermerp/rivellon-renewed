#include "features/notresponding.h"

#include <cstdio>
#include <utility>
#include <vector>

#include "core/config.h"
#include "core/imports.h"
#include "core/log.h"
#include "features/exploits.h"

namespace ddmod::features {
namespace {

constexpr DWORD kQuietMs = 1000;  // the game itself fetches every frame
constexpr DWORD kAgainMs = 100;
constexpr UINT kNoMessage = 0xBFFF;  // nobody posts it: the last number open to programs

using PeekFn = BOOL(WINAPI*)(MSG*, HWND, UINT, UINT, UINT);
using GetFn = BOOL(WINAPI*)(MSG*, HWND, UINT, UINT);
using ReadFn = std::size_t(__cdecl*)(void*, std::size_t, std::size_t, std::FILE*);
using OpenFn = std::FILE*(__cdecl*)(const char*, const char*);
using ReadFileFn = BOOL(WINAPI*)(HANDLE, void*, DWORD, DWORD*, OVERLAPPED*);

struct Activation {
    HWND window;
    WPARAM wParam;
    LPARAM lParam;
};

bool g_wanted = false;
PeekFn g_peek = nullptr;
GetFn g_get = nullptr;
ReadFn g_read = nullptr;
OpenFn g_open = nullptr;
ReadFileFn g_dialogRead = nullptr;
ReadFileFn g_storyRead = nullptr;
DWORD g_thread = 0;    // the one that loads and owns the window
DWORD g_gameTick = 0;  // the game's own last fetch
DWORD g_ownTick = 0;   // ours
DWORD g_longest = 0;   // between two looks while loading
int g_looks = 0;
bool g_looking = false;
std::vector<Activation> g_kept;

// Called by the window procedure's hook: true if the message has to wait. One that comes another way (the
// renderer changes the window) waits behind those that already do, or the game would end with an old state.
bool KeepActivation(HWND window, WPARAM wParam, LPARAM lParam) {
    if (!g_looking && g_kept.empty()) return false;
    g_kept.push_back({window, wParam, lParam});
    log::Debug("Loading: WM_ACTIVATE {:08X} kept", static_cast<unsigned>(wParam));
    return true;
}

// The game is about to fetch messages itself: now it gets what was kept, in the same order.
void GameFetches() {
    if (GetCurrentThreadId() != g_thread) return;
    if (g_looks) {
        log::Debug("Loading: looked for messages {} times, longest wait {} ms, {} kept", g_looks, g_longest, g_kept.size());
        g_looks = 0;
        g_longest = 0;
    }
    if (g_kept.empty()) return;
    const std::vector<Activation> kept = std::exchange(g_kept, {});
    for (const Activation& a : kept) HandleActivation(a.window, a.wParam, a.lParam);
}

void GameFetched() {
    if (GetCurrentThreadId() == g_thread) g_gameTick = g_ownTick = GetTickCount();
}

void Look() {
    if (GetCurrentThreadId() != g_thread || g_looking) return;
    const DWORD now = GetTickCount();
    if (now - g_gameTick < kQuietMs || now - g_ownTick < kAgainMs) return;
    if (now - g_ownTick > g_longest) g_longest = now - g_ownTick;
    ++g_looks;
    MSG message;
    g_looking = true;
    // The first lets a change of window in: without the filter a waiting key or timer would be found before
    // it. The second has Windows count the window as answering, which a filtered look does not.
    g_peek(&message, nullptr, kNoMessage, kNoMessage, PM_NOREMOVE);
    g_peek(&message, nullptr, 0, 0, PM_NOREMOVE);
    g_looking = false;
    g_ownTick = GetTickCount();
}

BOOL WINAPI PeekDetour(MSG* message, HWND window, UINT first, UINT last, UINT remove) {
    GameFetches();
    const BOOL result = g_peek(message, window, first, last, remove);
    GameFetched();
    return result;
}

BOOL WINAPI GetDetour(MSG* message, HWND window, UINT first, UINT last) {
    GameFetches();
    const BOOL result = g_get(message, window, first, last);
    GameFetched();
    return result;
}

std::size_t __cdecl ReadDetour(void* to, std::size_t size, std::size_t count, std::FILE* file) {
    Look();
    return g_read(to, size, count, file);
}

std::FILE* __cdecl OpenDetour(const char* name, const char* mode) {
    Look();
    return g_open(name, mode);
}

// The libraries for dialogs and story bring their own runtime.
template <ReadFileFn* original>
BOOL WINAPI ReadFileDetour(HANDLE file, void* to, DWORD size, DWORD* done, OVERLAPPED* overlapped) {
    Look();
    return (*original)(file, to, size, done, overlapped);
}

template <ReadFileFn* original>
void WatchLibrary(const wchar_t* name) {
    const HMODULE module = GetModuleHandleW(name);
    if (!module || !imports::Redirect(module, "ReadFile", reinterpret_cast<void*>(&ReadFileDetour<original>),
                                      reinterpret_cast<void**>(original))) {
        log::Debug("Loading: a library reads without a look for messages");
    }
}

}  // namespace

void ApplyNotRespondingFix(bool wine) {
    if (wine) return;
    if (!config::GetBool("Fixes", "NotResponding", true)) {
        log::Info("Loading: Windows may call the game \"not responding\" ([Fixes] NotResponding=0)");
        return;
    }
    g_wanted = true;
    DisableProcessWindowsGhosting();  // for the whole process; has no result
}

bool InstallLoadingMessagesAt(HMODULE module, void* windowProc) {
    g_thread = GetCurrentThreadId();
    g_gameTick = g_ownTick = GetTickCount();
    // Reading last: without the others nothing may be looked for.
    return HoldActivations(windowProc, &KeepActivation) &&
           imports::Redirect(module, "PeekMessageA", reinterpret_cast<void*>(&PeekDetour), reinterpret_cast<void**>(&g_peek)) &&
           imports::Redirect(module, "GetMessageA", reinterpret_cast<void*>(&GetDetour), reinterpret_cast<void**>(&g_get)) &&
           imports::Redirect(module, "fopen", reinterpret_cast<void*>(&OpenDetour), reinterpret_cast<void**>(&g_open)) &&
           imports::Redirect(module, "fread", reinterpret_cast<void*>(&ReadDetour), reinterpret_cast<void**>(&g_read));
}

bool InstallLoadingMessages() {
    if (!g_wanted) return false;
    const bool done = InstallLoadingMessagesAt(GetModuleHandleW(nullptr), GameWindowProcAddress());
    if (done) {
        WatchLibrary<&g_dialogRead>(L"DivDialogSystem.dll");
        WatchLibrary<&g_storyRead>(L"OsirisDLL.dll");
        log::Info("Loading: the window keeps answering ([Fixes] NotResponding=1)");
    } else {
        log::Warn("Loading: only the \"not responding\" copy of the window is switched off, the window does not answer");
    }
    return done;
}

}  // namespace ddmod::features
