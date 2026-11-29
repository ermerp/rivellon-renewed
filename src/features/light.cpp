#include "features/light.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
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

}  // namespace ddmod::features
