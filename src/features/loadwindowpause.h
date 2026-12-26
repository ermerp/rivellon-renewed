#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: a new game starts paused, its world black until a click, when the load window was opened and closed
// in the menu before (docs/re/input.md, "Pause on closing the load/save window"). Closing that window always
// sets the pause. After closing, the mod puts back what was before opening:
//  - LoadWindowPause: opened from the main menu or the Escape menu, where nothing pauses first: no pause stays.
//  - SaveWindowPause: the save window (and the load window by its key), for which the game pauses by itself and notes
//    that in a mark. Its own attempt to end that pause after saving fails, because the window is still open.
// A pause the player made before opening the window has no mark and stays.

// The window's constructor (__thiscall; mode 1 = load, 2 = save; returns the object).
inline constexpr std::string_view kDiscPlateCreatePattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC 0C 08 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 08 08 00 00 53 56 57 A1 "
    "?? ?? ?? ?? 33 C4 50 8D 84 24 1C 08 00 00 64 A3 00 00 00 00 8B F1 33 DB 89 74 24 14 89 5E 04 89 5E 08 89 5E 0C 89 "
    "5E 18 89 5E 1C 89 5E 20 89 5E 24 89 5E 28 89 5E 2C 8B 84 24 2C 08 00 00 53 56 68 ?? ?? ?? ?? C7 06";
inline constexpr std::uint32_t kDiscPlateCreateRva = 0x11F220;
inline constexpr std::size_t kDiscPlateCreateVtableOperand = 0x6D;

// The end of its destructor: counter down, then set the pause.
inline constexpr std::string_view kDiscPlatePausePattern =
    "8B 0D ?? ?? ?? ?? FF 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B CE C7 44 24 14 FF FF FF FF E8";
inline constexpr std::uint32_t kDiscPlatePauseRva = 0x11DF00;
inline constexpr std::size_t kDiscPlateClockOperand = 2;  // pointer to the clock object
// From the destructor's start to that place, and to the vtable it writes: the same as in the constructor.
inline constexpr std::size_t kDiscPlatePauseOffset = 0xA0;
inline constexpr std::size_t kDiscPlateDestroyVtableOperand = 0x2A;

// The key event that opens the load window: pauses and sets the mark "the game paused by itself".
inline constexpr std::string_view kOwnPausePattern =
    "8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 75 15 8B 0D ?? ?? ?? ?? C7 05 ?? ?? ?? ?? 01 00 00 00 E8 ?? ?? ?? ?? 68 80 00 "
    "00 00";
inline constexpr std::uint32_t kOwnPauseRva = 0x8AA51;
inline constexpr std::size_t kOwnPauseMarkOperand = 0x17;

struct LoadWindowPauseTargets {
    void* create = nullptr;
    void* destroy = nullptr;
    void* clearPause = nullptr;  // the game's own function that ends the pause (__thiscall on the clock object)
    void* const* clock = nullptr;
    int* ownPause = nullptr;  // the mark; only needed for SaveWindowPause
};

// Hooks the window's constructor and destructor. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallLoadWindowPauseFixAt(const LoadWindowPauseTargets& targets, bool loadWindow, bool saveWindow);

// Applies [Fixes] LoadWindowPause and SaveWindowPause (1 = on, default).
bool InstallLoadWindowPauseFix();

}  // namespace ddmod::features
