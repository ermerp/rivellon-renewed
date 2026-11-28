#include "features/light.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/patch.h"
#include "features/sight.h"
#include "game/exe.h"
#include "input/input.h"
#include "overlay/overlay.h"

namespace ddmod::features {
namespace {

using HeroLightFn = void(__thiscall*)(void* sprite, int cameraX, int cameraY, int inside);
using SkillByNameFn = void*(__fastcall*)(void* manager, void* edx, const char* name);

HeroLightFn g_heroLight = nullptr;
const int* g_screenHeight = nullptr;  // null: LightCircle=original
SkillByNameFn g_skillByName = nullptr;  // null: RangerSight=original
void* const* g_skillManager = nullptr;
int g_forcedStep = -1;  // test hotkey CycleRangerStep; -1 = the game's step
int g_loggedPercent = -1;
int g_loggedStep = -1;

std::string Lower(std::string_view text) {
    std::string value(text);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

// The player's Ranger sight step (the skill manager holds the player's skills), 0 if unknown.
int RangerSightStep() {
    if (!g_skillByName) return 0;
    if (g_forcedStep >= 0) return g_forcedStep;
    void* manager = g_skillManager ? *g_skillManager : nullptr;
    void* skill = manager && g_skillByName ? g_skillByName(manager, nullptr, kRangerSightSkill) : nullptr;
    if (!skill) return 0;
    int learned = 0, value = 0;
    std::memcpy(&learned, static_cast<std::uint8_t*>(skill) + kSkillLearnedField, sizeof(learned));
    std::memcpy(&value, static_cast<std::uint8_t*>(skill) + kSkillValueField, sizeof(value));
    return SkillStep(learned != 0, value);
}

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall. The game reads the
// percentage only within this call, so the raised value never outlives it.
void __fastcall HeroLightDetour(void* sprite, void* /*edx*/, int cameraX, int cameraY, int inside) {
    const int screen = g_screenHeight ? LightCirclePercent(*g_screenHeight) : 100;
    const int step = RangerSightStep();
    const int percent = HeroLightPercent(screen, step);
    if (percent != g_loggedPercent || step != g_loggedStep) {
        g_loggedPercent = percent;
        g_loggedStep = step;
        log::Debug("Light: the hero's light circle at {} % ({} % for the screen, Ranger sight step {})", percent,
                   screen, step);
    }
    if (percent == 100) {
        g_heroLight(sprite, cameraX, cameraY, inside);
        return;
    }
    auto* field = static_cast<std::uint8_t*>(sprite) + kHeroLightPercentField;
    int fade = 0;
    std::memcpy(&fade, field, sizeof(fade));
    const int raised = fade * percent / 100;
    std::memcpy(field, &raised, sizeof(raised));
    g_heroLight(sprite, cameraX, cameraY, inside);
    std::memcpy(field, &fade, sizeof(fade));
}

// Test hotkey (game thread): the step the circle uses from the next frame on, shown in the overlay.
void OnCycleRangerStep() {
    g_forcedStep = g_forcedStep >= kSkillSteps ? -1 : g_forcedStep + 1;  // game -> 0 -> 1 ... 5 -> game
    const std::string name = g_forcedStep < 0 ? "game" : std::to_string(g_forcedStep);
    log::Info("Light: Ranger sight step for the light circle: {} (hotkey)", name);
    overlay::ShowNotice(L"RangerStep=" + std::wstring(name.begin(), name.end()), 3);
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

RangerSight ParseRangerSight(std::string_view text, bool& valid) {
    const std::string value = Lower(text);
    valid = true;
    if (value == "skill") return RangerSight::Skill;
    if (value == "original") return RangerSight::Original;
    valid = false;
    return RangerSight::Skill;
}

int HeroLightPercent(int screenPercent, int step) {
    step = std::clamp(step, 0, kSkillSteps);
    constexpr int kDivisor = kRangerLightSightTiles;
    return (screenPercent * (kDivisor + step) + kDivisor / 2) / kDivisor;
}

int RangerLightBonus(int step) { return std::clamp(step, 0, kSkillSteps) * (100 / kRangerLightSightTiles); }

bool InstallLightCircleAt(void* heroLight, const int* screenHeight, void* skillByName, void* const* skillManager) {
    g_screenHeight = screenHeight;
    g_skillByName = reinterpret_cast<SkillByNameFn>(skillByName);
    g_skillManager = skillManager;
    g_forcedStep = -1;
    g_loggedPercent = -1;
    g_loggedStep = -1;
    return hooks::CreateRaw("HeroLight", heroLight, reinterpret_cast<void*>(&HeroLightDetour),
                            reinterpret_cast<void**>(&g_heroLight)) &&
           hooks::Enable("HeroLight");
}

bool InstallLightCircle() {
    const std::string text = config::GetString("Sight", "LightCircle", "screen");
    bool valid = true;
    const LightCircle mode = ParseLightCircle(text, valid);
    if (!valid) log::Warn("[Sight] LightCircle=\"{}\" is not screen or original - using screen", text);
    const std::string rangerText = config::GetString("Sight", "RangerSight", "skill");
    bool ranger = ParseRangerSight(rangerText, valid) == RangerSight::Skill;
    if (!valid) log::Warn("[Sight] RangerSight=\"{}\" is not skill or original - using skill", rangerText);
    if (mode == LightCircle::Original)
        log::Info("Light: the hero's light circle as in the original ([Sight] LightCircle=original)");
    if (!ranger) {
        log::Info("Light: Ranger sight as in the original ([Sight] RangerSight=original)");
        if (mode == LightCircle::Original) return false;
    }
    const std::uintptr_t light = game::Resolve({"HeroLight", kHeroLightPattern, 0, kHeroLightRva});
    if (!light) {
        log::Warn("Light: game code not found - the hero's light circle as in the original");
        return false;
    }
    std::uintptr_t height = 0;
    std::memcpy(&height, reinterpret_cast<const void*>(light + kHeroLightHeightOperandOffset), sizeof(height));
    std::uintptr_t skillByName = 0, skillManager = 0;
    if (ranger) {
        skillByName = game::Resolve({"SkillByName", kSkillByNamePattern, 0, kSkillByNameRva});
        const std::uintptr_t skillUser = game::Resolve({"SkillManager", kSkillManagerPattern, 0, kSkillManagerRva});
        if (skillUser) {
            std::memcpy(&skillManager, reinterpret_cast<const void*>(skillUser + kSkillManagerOperandOffset),
                        sizeof(skillManager));
        }
        if (!skillByName || !skillManager) {
            log::Warn("Light: skill code not found - Ranger sight as in the original");
            ranger = false;
            skillByName = skillManager = 0;
            if (mode == LightCircle::Original) return false;
        }
    }
    if (!InstallLightCircleAt(reinterpret_cast<void*>(light),
                              mode == LightCircle::Screen ? reinterpret_cast<const int*>(height) : nullptr,
                              reinterpret_cast<void*>(skillByName), reinterpret_cast<void* const*>(skillManager)))
        return false;
    if (mode == LightCircle::Screen)
        log::Info("Light: the hero's light circle grows with the screen height ([Sight] LightCircle=screen)");
    if (ranger) {
        log::Info("Light: each Ranger sight step widens the light circle by 1/{} ([Sight] RangerSight=skill)",
                  kRangerLightSightTiles);
        input::RegisterHotkey("CycleRangerStep", "", &OnCycleRangerStep);
    }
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
