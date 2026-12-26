#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include <windows.h>

namespace ddmod::features {

// Diagnostics (LogLevel=debug only): who pauses the game and who ends the pause, to find out why a new
// game sometimes starts paused with a black world (docs/re/input.md, "Pause on losing the window").
// Nothing in the game changes.

// The WM_ACTIVATE branch of the window procedure for wParam 0; its operands and calls lead to the rest.
inline constexpr std::string_view kDeactivatePattern =
    "8B 0D ?? ?? ?? ?? C6 05 ?? ?? ?? ?? 01 3B CE 0F 84 ?? ?? ?? ?? 39 35 ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? "
    "8B 0D ?? ?? ?? ?? A2 ?? ?? ?? ?? E8";
inline constexpr std::uint32_t kDeactivateRva = 0xCAC1;
inline constexpr std::size_t kDeactivateClockOperand = 2;       // pointer to the clock object
inline constexpr std::size_t kDeactivateMovieOperand = 23;      // "movie is playing" flag
inline constexpr std::size_t kDeactivateWasPausedOperand = 45;  // byte "was paused before"
inline constexpr std::size_t kDeactivateSetPauseCall = 49;      // E8: sets the pause

// The function that ends the pause (__thiscall on the clock object); it does nothing while its counter is above 0.
inline constexpr std::string_view kClearPausePattern =
    "83 3D ?? ?? ?? ?? 00 56 8B F1 7F 10 FF 15 ?? ?? ?? ?? 89 46 20 C7 46 18 00 00 00 00 5E C3";
inline constexpr std::uint32_t kClearPauseRva = 0x105B20;
inline constexpr std::size_t kClearPauseCounterOperand = 2;

inline constexpr std::size_t kClockPauseField = 0x18;

struct PauseLogTargets {
    void* setPause = nullptr;
    void* clearPause = nullptr;
    void* const* clock = nullptr;
    const int* counter = nullptr;
    const int* movie = nullptr;
    const std::uint8_t* wasPaused = nullptr;
};

// Hooks the two functions; hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallPauseLogAt(const PauseLogTargets& targets);

// Finds the places, hooks them and starts a thread that logs every other change of the pause.
bool InstallPauseLog();

// Called by the window procedure hook ([Fixes] MovieAltTab) around the game's handling of WM_ACTIVATE.
void LogActivate(bool handled, WPARAM wParam, LPARAM lParam);

}  // namespace ddmod::features
