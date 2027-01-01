#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::game {

// The game's main menu (docs/re/main-menu.md): whether it is on screen, and whether a game has begun.

// "Is a full-screen window open?" (no arguments; al = yes); its second address is that of the pointer to
// the main menu object. The same code in every edition.
inline constexpr std::string_view kFullScreenOpenPattern =
    "A1 ?? ?? ?? ?? 85 C0 74 09 83 78 30 00 74 03 B0 01 C3 A1 ?? ?? ?? ?? 85 C0 74 06 80 78 2C 00 75 EE";
inline constexpr std::uint32_t kFullScreenOpenRva = 0x7A6E0;
inline constexpr std::size_t kMainMenuOperand = 0x13;
inline constexpr std::size_t kMainMenuOpenOffset = 0x2C;  // byte: on screen

// What the watch needs: the place of the pointer, and the module whose import of COsiris::Load shows that a
// game begins. Every save and every new game goes through that function (docs/re/story-files.md).
// Exposed for the unit tests.
bool InstallMainMenuWatchAt(const std::uint8_t* const* menu, void* module, const char* loadName);

// Call while only the loading thread runs. False: unknown, MainMenuOpen and GameBegun stay false.
bool InstallMainMenuWatch();

bool MainMenuKnown();  // the watch is installed
bool MainMenuOpen();   // also while one of its windows (load, options, credits) is open
bool GameBegun();      // a save or a new game was loaded since the start of the program

}  // namespace ddmod::game
