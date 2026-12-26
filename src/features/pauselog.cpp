#include "features/pauselog.h"

#include <intrin.h>

#include <cstring>
#include <format>
#include <string>

#include "core/hooks.h"
#include "core/log.h"
#include "core/scanner.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

constexpr DWORD kPollIntervalMs = 50;

using PauseFn = void(__thiscall*)(void* clock);
PauseFn g_setPause = nullptr;
PauseFn g_clearPause = nullptr;
PauseLogTargets g_targets;

struct PauseState {
    const void* clock = nullptr;
    int pause = -1;  // -1: no clock object
    int counter = 0;
    int movie = 0;
    int wasPaused = 0;

    bool operator==(const PauseState&) const = default;
};

PauseState ReadState() {
    PauseState state;
    state.clock = *g_targets.clock;
    state.counter = *g_targets.counter;
    state.movie = *g_targets.movie;
    state.wasPaused = *g_targets.wasPaused;
    // The polling thread may meet a clock object that is just being freed, so no plain read.
    int pause = 0;
    if (state.clock && ReadProcessMemory(GetCurrentProcess(), static_cast<const std::uint8_t*>(state.clock) + kClockPauseField,
                                         &pause, sizeof(pause), nullptr)) {
        state.pause = pause;
    }
    return state;
}

std::string ToText(const PauseState& s) {
    return std::format("pause {}, was paused {}, counter {}, movie {}, clock {:08X}", s.pause, s.wasPaused, s.counter, s.movie,
                       reinterpret_cast<std::uintptr_t>(s.clock));
}

void __fastcall SetPauseDetour(void* clock, void* /*edx*/) {
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    g_setPause(clock);
    log::Debug("Pause: set by {:08X} ({})", caller, ToText(ReadState()));
}

void __fastcall ClearPauseDetour(void* clock, void* /*edx*/) {
    const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    g_clearPause(clock);
    log::Debug("Pause: end asked by {:08X} ({})", caller, ToText(ReadState()));
}

// Catches what the hooks do not see: direct writes and a new clock object.
DWORD WINAPI PollThread(LPVOID) {
    PauseState last;
    for (;;) {
        const PauseState now = ReadState();
        if (now != last) {
            log::Debug("Pause: state now {}", ToText(now));
            last = now;
        }
        Sleep(kPollIntervalMs);
    }
}

}  // namespace

bool InstallPauseLogAt(const PauseLogTargets& targets) {
    if (!targets.setPause || !targets.clearPause || !targets.clock || !targets.counter || !targets.movie || !targets.wasPaused) {
        return false;
    }
    g_targets = targets;
    return hooks::CreateRaw("SetPause", targets.setPause, reinterpret_cast<void*>(&SetPauseDetour),
                            reinterpret_cast<void**>(&g_setPause)) &&
           hooks::CreateRaw("ClearPause", targets.clearPause, reinterpret_cast<void*>(&ClearPauseDetour),
                            reinterpret_cast<void**>(&g_clearPause)) &&
           hooks::Enable("SetPause") && hooks::Enable("ClearPause");
}

bool InstallPauseLog() {
    const std::uintptr_t off = game::Resolve({"Deactivate", kDeactivatePattern, 0, kDeactivateRva});
    const std::uintptr_t clear = game::Resolve({"ClearPause", kClearPausePattern, 0, kClearPauseRva});
    if (!off || !clear) {
        log::Debug("Pause log: game code not found");
        return false;
    }
    PauseLogTargets targets;
    targets.setPause = reinterpret_cast<void*>(scanner::FollowRel32(off + kDeactivateSetPauseCall + 1));
    targets.clearPause = reinterpret_cast<void*>(clear);
    targets.clock = reinterpret_cast<void* const*>(scanner::ReadU32(off + kDeactivateClockOperand));
    targets.counter = reinterpret_cast<const int*>(scanner::ReadU32(clear + kClearPauseCounterOperand));
    targets.movie = reinterpret_cast<const int*>(scanner::ReadU32(off + kDeactivateMovieOperand));
    targets.wasPaused = reinterpret_cast<const std::uint8_t*>(scanner::ReadU32(off + kDeactivateWasPausedOperand));
    if (!InstallPauseLogAt(targets)) {
        log::Debug("Pause log: could not be installed");
        return false;
    }
    if (const HANDLE thread = CreateThread(nullptr, 0, &PollThread, nullptr, 0, nullptr)) CloseHandle(thread);
    log::Debug("Pause log: on (set {:08X}, end {:08X})", reinterpret_cast<std::uintptr_t>(targets.setPause), clear);
    return true;
}

void LogActivate(bool handled, WPARAM wParam, LPARAM lParam) {
    if (!g_targets.clock || !log::Enabled(log::Level::Debug)) return;
    // The game compares the whole wParam with 0, so the upper half (minimized) counts too.
    log::Debug("Window message WM_ACTIVATE {:08X} (other hwnd {:08X}) {}: {}", static_cast<std::uint32_t>(wParam),
               static_cast<std::uint32_t>(lParam), handled ? "handled" : "arrives", ToText(ReadState()));
}

}  // namespace ddmod::features
