#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::game {

// The game's main menu (docs/re/main-menu.md): whether it is on screen while no game runs.

// "Is a full-screen window open?" (no arguments; al = yes); its second address is that of the pointer to
// the main menu object. The same code in every edition.
inline constexpr std::string_view kFullScreenOpenPattern =
    "A1 ?? ?? ?? ?? 85 C0 74 09 83 78 30 00 74 03 B0 01 C3 A1 ?? ?? ?? ?? 85 C0 74 06 80 78 2C 00 75 EE";
inline constexpr std::uint32_t kFullScreenOpenRva = 0x7A6E0;
inline constexpr std::size_t kMainMenuOperand = 0x13;
inline constexpr std::size_t kMainMenuOpenOffset = 0x2C;  // byte: on screen

inline constexpr std::size_t kMainMenuNoGameOffset = 0x45;  // byte: opened while no game runs, cleared when it closes

// Call while only the loading thread runs. False: unknown, StartMenuOpen stays false.
bool FindMainMenu();
void SetMainMenuPlace(const std::uint8_t* const* menu);  // exposed for the unit tests

bool MainMenuKnown();
bool StartMenuOpen();  // also while one of its windows (load, options, credits) is open; not the Escape menu of a game

}  // namespace ddmod::game
