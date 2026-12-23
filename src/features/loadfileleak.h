#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Fix: every load leaves files open until the game crashes (docs/re/load-leak.md). The reader of the
// hero's animation table opens static\heroes\<hero>.key and never closes it; after about a hundred
// loads in one sitting the 256 streams the game allows itself are used up. The mod notes the stream
// that this one fopen call returns and closes it when the reader is done. No other fopen of the game
// is touched.

// The reader (__thiscall on the animation table; file path), from its start to the check after the
// first read. The jump at its end leads to the one way out, right behind kKeyReaderEndPattern.
inline constexpr std::string_view kKeyReaderPattern =
    "6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 B8 0C 15 02 00 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 33 C4 89 84 24 08 15 02 "
    "00 53 55 56 A1 ?? ?? ?? ?? 33 C4 50 8D 84 24 1C 15 02 00 64 A3 00 00 00 00 8B 84 24 2C 15 02 00 68 ?? ?? ?? ?? "
    "50 8B F1 E8 ?? ?? ?? ?? 8B E8 55 E8 ?? ?? ?? ?? 83 C4 0C 85 C0 0F 85 75 01 00 00";
inline constexpr std::uint32_t kKeyReaderRva = 0x10A840;
inline constexpr std::size_t kKeyReaderOpenCallOffset = 0x4D;  // E8: fopen (__cdecl)
// The end of its loop and the way out, which shows that the reader does not close the file itself.
inline constexpr std::string_view kKeyReaderEndPattern =
    "8D 4C 24 10 C7 84 24 24 15 02 00 FF FF FF FF E8 ?? ?? ?? ?? 55 E8 ?? ?? ?? ?? 83 C4 04 85 C0 0F 84 96 FE FF FF "
    "8B 8C 24 1C 15 02 00 64 89 0D 00 00 00 00 59 5E 5D 5B 8B 8C 24 08 15 02 00 33 CC E8 ?? ?? ?? ?? 81 C4 18 15 02 "
    "00 C2 04 00";
inline constexpr std::uint32_t kKeyReaderEndRva = 0x10A9F5;

using CloseFn = int(__cdecl*)(void* stream);

// fclose of the C runtime that the import thunk `openThunk` (FF 25: jmp [import]) leads to, so a
// stream is closed by the runtime that opened it. nullptr if there is no such thunk or export.
CloseFn CloseOfSameRuntime(const void* openThunk);

// Hooks the reader and redirects its fopen call; `close` gets every stream that call opened.
// hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallLoadFileLeakFixAt(void* reader, CloseFn close);

// Applies [Fixes] LoadFileLeak (1 = on, default).
bool InstallLoadFileLeakFix();

}  // namespace ddmod::features
