#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ddmod::features {

// Shroud reveal around the hero (docs/re/minimap-shroud.md). On every update the hero asks the
// renderer to lift the black shroud around his position; the size he passes is his current sight,
// and the renderer clears an octagon of about sight / 2 - sight / 6 cells of 64 px in each
// direction (320 px for sight 14, the outer radius of the light circle outside). Sized for
// 800x600 like the light circle (features/light.h), it stays a small patch at today's
// resolutions. [Sight] Reveal=screen scales the size by the light circle's factor
// (LightCirclePercent: screen height / 600), so the cleared area grows with the circle and sight
// bonuses keep their share. The grid's cells are square on screen, so the octagon reaches as far
// up and down as sideways - beyond the top and bottom edge of a wide screen (768 px against 720 at
// 2560x1440). [Sight] RevealHeight sets the reach up and down, never beyond the reach sideways:
// aspect = sideways reach × height / width (the human's choice), edge = up to one cell inside the
// screen's edge, round = as far as sideways (the game's own method); edge and aspect clear the same octagon with the mod's own code in the grid the
// layer hands out (method +0xDC), lowering each cell's darkness by one per update as the game does.

// The reveal call in the hero's update: the four "no camera script" tests, the hero test, the
// sight load and the call through the renderer's layer object (method +0xD4: x, y, 0, 0, size).
inline constexpr std::string_view kRevealCallPattern =
    "83 3D ?? ?? ?? ?? 00 7D 51 83 3D ?? ?? ?? ?? 00 7D 48 83 3D ?? ?? ?? ?? 00 7D 3F 83 3D ?? ?? ?? ?? 00 7D 36 66 83 "
    "BE 14 02 00 00 00 75 2C 8B 56 2C 8B 52 20 8B 0D ?? ?? ?? ?? 8B 01 8B 80 D4 00 00 00 52 8B 56 20 2B 56 14 6A 00 "
    "03 56 08 6A 00 52 8B 56 1C 03 56 04 52 FF D0";
// RVA of the match in the verified 1.0062A build (fallback only, rule 8).
inline constexpr std::uint32_t kRevealCallRva = 0x41A84;
// The load of the layer's method (mov eax,[eax+0xD4]); the mod replaces it with mov eax,<detour>
// plus a nop, so the game's call eax lands in the detour with the same arguments.
inline constexpr std::size_t kRevealMethodLoadOffset = 0x3C;
inline constexpr std::size_t kRevealMethodSlot = 0xD4;
// The layer's method that returns the shroud grid (__thiscall, no arguments): one byte per cell
// of 64 world units, kShroudColumns per row, kShroudRows rows; low nibble = darkness (0 = clear),
// bit 4 = kept dark.
inline constexpr std::size_t kShroudGridSlot = 0xDC;
inline constexpr int kShroudColumns = 0x201, kShroudRows = 0x401, kShroudCellShift = 6;
inline constexpr std::uint8_t kShroudLevelMask = 0x0F, kShroudKeepDark = 0x10;
inline constexpr std::array<std::uint8_t, 6> kOriginalRevealLoad = {0x8B, 0x80, 0xD4, 0x00, 0x00, 0x00};
// The screen height global: operand of mov ebx,[height] in the walk circle check's start
// (kScreenWidthPattern, features/sight.h), which no other feature changes.
inline constexpr std::size_t kScreenHeightOperandOffset = 13;

enum class SightReveal { Screen, Original };
enum class RevealHeight { Edge, Aspect, Round };

// [Sight] Reveal: screen (default) or original. Invalid text gives the default and `valid` = false.
SightReveal ParseSightReveal(std::string_view text, bool& valid);

// [Sight] RevealHeight: aspect (default), edge or round. Invalid text gives the default and
// `valid` = false.
RevealHeight ParseRevealHeight(std::string_view text, bool& valid);

// The size passed for `sight` at `screenHeight` lines: sight × LightCirclePercent, rounded.
int RevealSize(int sight, int screenHeight);

// The octagon the game clears for `size`, in cells: reach sideways (size / 2 - size / 6) and the
// half height of its full-width band (size / 6); the width shrinks by one cell per row beyond it.
// `rows` is the reach up and down: as sideways for round; for edge at most the screen's half
// height in cells minus one; for aspect sideways × height / width (at least the band); never more
// than sideways.
struct RevealShape {
    int across = 0;
    int band = 0;
    int rows = 0;
};
RevealShape RevealShapeFor(int size, RevealHeight height, int screenWidth, int screenHeight);

// Lowers the darkness of every cell of `shape` around cell (`column`, `row`) by one, except cells
// kept dark - the game's rule, with the rows stretched or squeezed to `shape.rows`.
void RevealCells(std::uint8_t* grid, int column, int row, const RevealShape& shape);

// The bytes that replace kOriginalRevealLoad: mov eax, `detour`; nop.
std::array<std::uint8_t, 6> RevealLoadCode(std::uintptr_t detour);

// Rewrites the method load at `revealCall` + kRevealMethodLoadOffset (checked against the original
// bytes) to call the mod's detour; `screenWidth`/`screenHeight` point to the game's screen size.
// Exposed for the unit tests.
bool InstallRevealAt(std::uintptr_t revealCall, const int* screenWidth, const int* screenHeight, RevealHeight height);

// Applies [Sight] Reveal; call while only the loading thread runs, after game::IdentifyExe.
bool InstallReveal();

}  // namespace ddmod::features
