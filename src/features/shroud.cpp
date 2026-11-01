#include "features/shroud.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/log.h"
#include "core/patch.h"
#include "features/light.h"
#include "features/sight.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using RevealFn = void(__thiscall*)(void* layer, int x, int y, int a, int b, int size);
using GridFn = std::uint8_t*(__thiscall*)(void* layer);

const int* g_screenWidth = nullptr;
const int* g_screenHeight = nullptr;
RevealHeight g_height = RevealHeight::Aspect;
int g_loggedSize = -1;

// The game's division of a world coordinate by the cell size (rounds toward zero).
int CellOf(int world) { return world / (1 << kShroudCellShift); }

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

// Called by the game's call eax in place of the layer's method (__fastcall stands in for
// __thiscall, see FontInitDetour in fontmode.cpp): hands the scaled size on to that method, or
// clears the reshaped octagon itself for RevealHeight edge and aspect.
void __fastcall RevealDetour(void* layer, void* /*edx*/, int x, int y, int a, int b, int size) {
    const int height = *g_screenHeight;
    const int scaled = RevealSize(size, height);
    const RevealShape shape = RevealShapeFor(scaled, g_height, *g_screenWidth, height);
    if (scaled != g_loggedSize) {
        g_loggedSize = scaled;
        log::Debug("Shroud: reveal size {} for sight {} at {} lines: {} cells across, {} up and down", scaled, size,
                   height, shape.across, shape.rows);
    }
    void* const* methods = *static_cast<void* const* const*>(layer);
    std::uint8_t* grid = nullptr;
    if (shape.rows != shape.across) grid = reinterpret_cast<GridFn>(methods[kShroudGridSlot / sizeof(void*)])(layer);
    if (!grid) {
        reinterpret_cast<RevealFn>(methods[kRevealMethodSlot / sizeof(void*)])(layer, x, y, a, b, scaled);
        return;
    }
    RevealCells(grid, CellOf(x), CellOf(y), shape);
}

}  // namespace

SightReveal ParseSightReveal(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return SightReveal::Screen;
    if (value == "original") return SightReveal::Original;
    valid = false;
    return SightReveal::Screen;
}

RevealHeight ParseRevealHeight(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "edge") return RevealHeight::Edge;
    if (value == "aspect") return RevealHeight::Aspect;
    if (value == "round") return RevealHeight::Round;
    valid = false;
    return RevealHeight::Aspect;
}

RevealShape RevealShapeFor(int size, RevealHeight height, int screenWidth, int screenHeight) {
    RevealShape shape;
    shape.across = size / 2 - size / 6;
    shape.band = size / 6;
    shape.rows = shape.across;
    // Up to 600 lines the reach fits the screen as in the game.
    if (screenHeight <= kOriginalScreenHeight || screenWidth <= 0) return shape;
    if (height == RevealHeight::Edge) {
        const int inside = screenHeight / 2 / (1 << kShroudCellShift) - 1;
        shape.rows = std::max(0, std::min(shape.across, inside));
    } else if (height == RevealHeight::Aspect) {
        shape.rows = std::min(shape.across, std::max(shape.band, (shape.across * screenHeight + screenWidth / 2) / screenWidth));
    }
    return shape;
}

void RevealCells(std::uint8_t* grid, int column, int row, const RevealShape& shape) {
    for (int dy = -shape.rows; dy <= shape.rows; ++dy) {
        const int cellRow = row + dy;
        if (cellRow < 0 || cellRow >= kShroudRows) continue;
        // The row's distance in the game's octagon, whose rows reach as far as its columns.
        const int distance = shape.rows > 0 ? (std::abs(dy) * shape.across + shape.rows / 2) / shape.rows : 0;
        const int half = distance <= shape.band ? shape.across : shape.across - (distance - shape.band);
        if (half < 0) continue;
        std::uint8_t* cells = grid + static_cast<std::size_t>(cellRow) * kShroudColumns;
        for (int cellColumn = std::max(0, column - half); cellColumn <= std::min(kShroudColumns - 1, column + half);
             ++cellColumn) {
            std::uint8_t& cell = cells[cellColumn];
            if ((cell & kShroudLevelMask) != 0 && (cell & kShroudKeepDark) == 0) {
                cell = static_cast<std::uint8_t>((cell & ~kShroudLevelMask) | ((cell & kShroudLevelMask) - 1));
            }
        }
    }
}

int RevealSize(int sight, int screenHeight) { return (sight * LightCirclePercent(screenHeight) + 50) / 100; }

std::array<std::uint8_t, 6> RevealLoadCode(std::uintptr_t detour) {
    std::array<std::uint8_t, 6> code = {0xB8, 0, 0, 0, 0, 0x90};
    const auto value = static_cast<std::uint32_t>(detour);
    std::memcpy(&code[1], &value, sizeof(value));
    return code;
}

bool InstallRevealAt(std::uintptr_t revealCall, const int* screenWidth, const int* screenHeight, RevealHeight height) {
    const std::uintptr_t load = revealCall + kRevealMethodLoadOffset;
    if (std::memcmp(reinterpret_cast<const void*>(load), kOriginalRevealLoad.data(), kOriginalRevealLoad.size()) != 0) {
        log::Warn("Shroud: unexpected code at {:08X} - reveal as in the original", load);
        return false;
    }
    g_screenWidth = screenWidth;
    g_screenHeight = screenHeight;
    g_height = height;
    g_loggedSize = -1;
    return patch::WriteCode("Reveal", load, RevealLoadCode(reinterpret_cast<std::uintptr_t>(&RevealDetour)));
}

bool InstallReveal() {
    const std::string text = config::GetString("Sight", "Reveal", "screen");
    bool valid = true;
    const SightReveal mode = ParseSightReveal(text, valid);
    if (!valid) log::Warn("[Sight] Reveal=\"{}\" is not screen or original - using screen", text);
    if (mode == SightReveal::Original) {
        log::Info("Shroud: reveal around the hero as in the original ([Sight] Reveal=original)");
        return false;
    }
    const std::uintptr_t call = game::Resolve({"RevealCall", kRevealCallPattern, 0, kRevealCallRva});
    const std::uintptr_t circle = game::Resolve({"ScreenWidth", kScreenWidthPattern, 0, kScreenWidthRva});
    if (!call || !circle) {
        log::Warn("Shroud: game code not found - reveal as in the original");
        return false;
    }
    const std::string heightText = config::GetString("Sight", "RevealHeight", "aspect");
    const RevealHeight shape = ParseRevealHeight(heightText, valid);
    if (!valid) log::Warn("[Sight] RevealHeight=\"{}\" is not aspect, edge or round - using aspect", heightText);
    std::uintptr_t width = 0, height = 0;
    std::memcpy(&width, reinterpret_cast<const void*>(circle + kScreenWidthOperandOffset), sizeof(width));
    std::memcpy(&height, reinterpret_cast<const void*>(circle + kScreenHeightOperandOffset), sizeof(height));
    if (!InstallRevealAt(call, reinterpret_cast<const int*>(width), reinterpret_cast<const int*>(height), shape)) {
        return false;
    }
    static constexpr const char* kShapeNames[] = {"edge", "aspect", "round"};
    log::Info("Shroud: the area revealed around the hero grows with the screen height ([Sight] Reveal=screen, "
              "RevealHeight={})", kShapeNames[static_cast<int>(shape)]);
    return true;
}

}  // namespace ddmod::features
