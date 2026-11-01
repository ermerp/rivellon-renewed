#include "features/light.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/patch.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using HeroLightFn = void(__thiscall*)(void* sprite, int cameraX, int cameraY, int inside);

HeroLightFn g_heroLight = nullptr;
const int* g_screenHeight = nullptr;
int g_loggedPercent = -1;

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall. The game reads the
// percentage only within this call, so the raised value never outlives it.
void __fastcall HeroLightDetour(void* sprite, void* /*edx*/, int cameraX, int cameraY, int inside) {
    const int percent = LightCirclePercent(*g_screenHeight);
    if (percent == 100) {
        g_heroLight(sprite, cameraX, cameraY, inside);
        return;
    }
    if (percent != g_loggedPercent) {
        g_loggedPercent = percent;
        log::Debug("Light: the hero's light circle at {} % for {} lines", percent, *g_screenHeight);
    }
    auto* field = static_cast<std::uint8_t*>(sprite) + kHeroLightPercentField;
    int fade = 0;
    std::memcpy(&fade, field, sizeof(fade));
    const int raised = fade * percent / 100;
    std::memcpy(field, &raised, sizeof(raised));
    g_heroLight(sprite, cameraX, cameraY, inside);
    std::memcpy(field, &fade, sizeof(fade));
}

using FloorDrawFn = void(__thiscall*)(void* view, int cameraX, int cameraY);

FloorDrawFn g_floorDraw = nullptr;
std::uintptr_t g_floorThreshold = 0;
const int* g_floorScreenHeight = nullptr;
int g_floorWritten = kFloorInsideOriginalThreshold;

// The game draws the floor on one thread; the immediate changes before the call reads it.
void __fastcall FloorDrawDetour(void* view, void* /*edx*/, int cameraX, int cameraY) {
    const int threshold = InsideFloorThreshold(*g_floorScreenHeight);
    if (threshold != g_floorWritten) {
        std::uint8_t bytes[4] = {};
        std::memcpy(bytes, &threshold, sizeof(bytes));
        if (patch::WriteCode("InsideFloor", g_floorThreshold, bytes)) {
            g_floorWritten = threshold;
            log::Debug("Light: floor counts as inside from y {:#x} for {} lines", threshold, *g_floorScreenHeight);
        }
    }
    g_floorDraw(view, cameraX, cameraY);
}

}  // namespace

LightCircle ParseLightCircle(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return LightCircle::Screen;
    if (value == "original") return LightCircle::Original;
    valid = false;
    return LightCircle::Screen;
}

int LightCirclePercent(int screenHeight) {
    if (screenHeight <= kOriginalScreenHeight) return 100;
    return (screenHeight * 100 + kOriginalScreenHeight / 2) / kOriginalScreenHeight;
}

bool InstallLightCircleAt(void* heroLight, const int* screenHeight) {
    g_screenHeight = screenHeight;
    g_loggedPercent = -1;
    return hooks::CreateRaw("HeroLight", heroLight, reinterpret_cast<void*>(&HeroLightDetour),
                            reinterpret_cast<void**>(&g_heroLight)) &&
           hooks::Enable("HeroLight");
}

bool InstallLightCircle() {
    const std::string text = config::GetString("Sight", "LightCircle", "screen");
    bool valid = true;
    const LightCircle mode = ParseLightCircle(text, valid);
    if (!valid) log::Warn("[Sight] LightCircle=\"{}\" is not screen or original - using screen", text);
    if (mode == LightCircle::Original) {
        log::Info("Light: the hero's light circle as in the original ([Sight] LightCircle=original)");
        return false;
    }
    const std::uintptr_t light = game::Resolve({"HeroLight", kHeroLightPattern, 0, kHeroLightRva});
    if (!light) {
        log::Warn("Light: game code not found - the hero's light circle as in the original");
        return false;
    }
    std::uintptr_t height = 0;
    std::memcpy(&height, reinterpret_cast<const void*>(light + kHeroLightHeightOperandOffset), sizeof(height));
    if (!InstallLightCircleAt(reinterpret_cast<void*>(light), reinterpret_cast<const int*>(height))) return false;
    log::Info("Light: the hero's light circle grows with the screen height ([Sight] LightCircle=screen)");
    return true;
}

InsideFloor ParseInsideFloor(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "screen") return InsideFloor::Screen;
    if (value == "original") return InsideFloor::Original;
    valid = false;
    return InsideFloor::Screen;
}

int InsideFloorThreshold(int screenHeight) {
    if (screenHeight <= kOriginalScreenHeight) return kFloorInsideOriginalThreshold;
    return kFloorInsideOriginalThreshold - (screenHeight / 2 - kOriginalScreenHeight / 2);
}

bool InstallInsideFloorAt(void* floorDraw, std::uintptr_t threshold, const int* screenHeight) {
    g_floorThreshold = threshold;
    g_floorScreenHeight = screenHeight;
    std::memcpy(&g_floorWritten, reinterpret_cast<const void*>(threshold), sizeof(g_floorWritten));
    return hooks::CreateRaw("FloorDraw", floorDraw, reinterpret_cast<void*>(&FloorDrawDetour),
                            reinterpret_cast<void**>(&g_floorDraw)) &&
           hooks::Enable("FloorDraw");
}

bool InstallInsideFloor() {
    const std::string text = config::GetString("Sight", "InsideFloor", "screen");
    bool valid = true;
    const InsideFloor mode = ParseInsideFloor(text, valid);
    if (!valid) log::Warn("[Sight] InsideFloor=\"{}\" is not screen or original - using screen", text);
    if (mode == InsideFloor::Original) {
        log::Info("Light: the floor's inside test as in the original ([Sight] InsideFloor=original)");
        return false;
    }
    const std::uintptr_t draw = game::Resolve({"FloorDraw", kFloorDrawPattern, 0, kFloorDrawRva});
    const std::uintptr_t test = game::Resolve({"FloorInside", kFloorInsidePattern, 0, kFloorInsideRva});
    int original = 0;
    if (test) std::memcpy(&original, reinterpret_cast<const void*>(test + kFloorInsideThresholdOffset), sizeof(original));
    if (!draw || !test || original != kFloorInsideOriginalThreshold) {
        log::Warn("Light: game code not found - the floor's inside test as in the original");
        return false;
    }
    std::uintptr_t height = 0;
    std::memcpy(&height, reinterpret_cast<const void*>(test + kFloorInsideHeightOperandOffset), sizeof(height));
    if (!InstallInsideFloorAt(reinterpret_cast<void*>(draw), test + kFloorInsideThresholdOffset,
                              reinterpret_cast<const int*>(height)))
        return false;
    log::Info("Light: the floor counts as inside as on an 800x600 screen ([Sight] InsideFloor=screen)");
    return true;
}

}  // namespace ddmod::features
