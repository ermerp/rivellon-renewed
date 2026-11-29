#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace ddmod::features {

// 3D shadows on by default (docs/decisions.md). The option "3D shadows" of the game's performance
// page is a field of the renderer's configuration block (DllSlashedGetInfo(5), 13 dwords), which
// slashed-d3d6.cfg keeps between runs (docs/re/config-files.md). Without it walls cast no shadow
// and the hero's light circle shines through them into the next room (docs/re/lighting.md).
// The game hands the block to one function to apply it: once at the renderer start, again when a
// video or performance page is applied and around movies. The hook sets the field on the first
// call (the start) and, when a later call carries another value, takes the player's choice over
// into [Features] Shadows. [Features] Shadows: 1 = on (default), 0 = off, keep = as
// slashed-d3d6.cfg says.

// "3D shadows" field of the renderer's configuration block (dword, nonzero = on).
inline constexpr std::size_t kShadowsField = 0x24;
// The function that applies a configuration block (__cdecl: block, window, callback, two values
// from the settings object; returns nonzero on success).
inline constexpr std::string_view kApplyRendererConfigPattern =
    "56 8B 74 24 08 8B 06 3B 05 ?? ?? ?? ?? 74 4E E8 ?? ?? ?? ?? 8B 4C 24 18 8B 54 24 14 8B 44 24 10 "
    "51 8B 4C 24 10 52 8B 16 50 51 52 E8";
inline constexpr std::uint32_t kApplyRendererConfigRva = 0x157D00;

// [Features] Shadows: true = on, false = off, nullopt = keep (slashed-d3d6.cfg decides). Invalid
// text gives the default (on) and `valid` = false.
std::optional<bool> ParseShadows(std::string_view text, bool& valid);

// Hooks `applyConfig` so that its first call applies `shadowsOn`, and later calls whose block
// carries another value report it to `onChange` (may be null). hooks::Init must have succeeded.
// Exposed for the unit tests.
bool InstallShadowsAt(void* applyConfig, bool shadowsOn, void (*onChange)(bool shadowsOn));

// Applies [Features] Shadows. Must run in DllMain, before the renderer starts.
bool InstallShadows();

}  // namespace ddmod::features
