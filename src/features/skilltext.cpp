#include "features/skilltext.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "features/sight.h"
#include "game/exe.h"

namespace ddmod::features {
namespace {

using ReadFn = void(__thiscall*)(void* manager, const char* path);
using SkillByNameFn = void*(__fastcall*)(void* manager, void* edx, const char* name);
using SkillFn = void(__thiscall*)(void* skill);
using StrdupFn = char*(__cdecl*)(const char* text);
using FreeFn = void(__cdecl*)(void* memory);

ReadFn g_read = nullptr;
SkillFn g_skillSave = nullptr;
SkillFn g_skillLoad = nullptr;
SkillByNameFn g_skillByName = nullptr;
StrdupFn g_strdup = nullptr;
FreeFn g_free = nullptr;
bool g_speedLine = false;
bool g_leadLine = false;
// Game thread only: the language of the last skills.txt, Elven Sight's id (skill +0x30) and its
// step texts as the game had them before the mod's lines replaced them (saves get these).
SkillTextLanguage g_language = SkillTextLanguage::Unknown;
int g_elvenSightId = 0;
std::string g_original[5];
const char* g_ours[5] = {};

// Latin-1 lines; %s marks where the number goes. A hex escape is closed with "" before a letter
// that would continue it.
struct Lines {
    const char* sight;
    const char* speed;
    const char* lead;
};
constexpr Lines kLines[] = {
    {"Eure Sichtweite wird um %s erh\xF6ht", "Eure Pfeile fliegen %s Prozent schneller",
     "Ihr trefft laufende Gegner %s Prozent besser"},
    {"Your sight range increases by %s", "Your arrows fly %s percent faster", "You hit moving enemies %s percent better"},
    {"La port\xE9" "e de votre vue augmente de %s", "Vos fl\xE8" "ches volent %s pour cent plus vite",
     "Vous touchez les ennemis en mouvement %s pour cent mieux"},
};

std::string Fill(const char* line, int number) {
    std::string text(line);
    const std::size_t at = text.find("%s");
    return text.replace(at, 2, std::to_string(number));
}

char** StepTexts(void* skill) {
    return reinterpret_cast<char**>(static_cast<std::uint8_t*>(skill) + kSkillStepTextField);
}

bool IsElvenSight(void* skill) {
    return skill && g_elvenSightId != 0 && *reinterpret_cast<int*>(static_cast<std::uint8_t*>(skill) + kSkillIdField) == g_elvenSightId;
}

// Puts the mod's lines in place of the game's step texts and keeps the game's (from skills.txt or
// a save) for saving.
void Apply(void* skill) {
    if (g_language == SkillTextLanguage::Unknown) return;
    char** texts = StepTexts(skill);
    for (int i = 0; i < 5; ++i) {
        char* old = texts[i];
        if (old && old == g_ours[i]) continue;  // already the mod's
        g_original[i] = old ? old : "";
        // The reader turns "\n" into a line break; keep whatever the text uses.
        const std::string_view newline = old && std::strstr(old, "\\n") ? "\\n" : "\n";
        const std::string text = ElvenSightStepText(g_language, i + 1, g_speedLine, g_leadLine, newline);
        char* fresh = g_strdup(text.c_str());
        if (!fresh) continue;
        texts[i] = fresh;
        g_ours[i] = fresh;
        if (old) g_free(old);
    }
}

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall.
void __fastcall ReadDetour(void* manager, void* /*edx*/, const char* path) {
    g_read(manager, path);
    g_language = LanguageFromPath(path ? path : "");
    void* skill = manager ? g_skillByName(manager, nullptr, kElvenSightSkill) : nullptr;
    log::Debug("Skill text: {} read into manager {}, Elven Sight {}", path ? path : "?", manager, skill);
    if (!skill) return;
    if (g_language == SkillTextLanguage::Unknown) {
        log::Info("Skill text: no own lines for {} - Elven Sight's text as in the game", path);
        return;
    }
    g_elvenSightId = *reinterpret_cast<int*>(static_cast<std::uint8_t*>(skill) + kSkillIdField);
    Apply(skill);
    log::Info("Skill text: Elven Sight's steps show the total sight bonus{}", g_speedLine || g_leadLine
                                                                               ? " and the arrows' speed and lead"
                                                                               : "");
}

// A save stores every skill's texts and loading takes them back (docs/re/visibility.md): saves
// get the game's texts, so nothing of the mod stays in them; after loading the mod's lines return.
void __fastcall SkillSaveDetour(void* skill, void* /*edx*/) {
    if (!IsElvenSight(skill)) return g_skillSave(skill);
    char** texts = StepTexts(skill);
    char* ours[5];
    for (int i = 0; i < 5; ++i) {
        ours[i] = texts[i];
        if (texts[i] && texts[i] == g_ours[i]) texts[i] = const_cast<char*>(g_original[i].c_str());
    }
    g_skillSave(skill);
    for (int i = 0; i < 5; ++i) texts[i] = ours[i];
}

void __fastcall SkillLoadDetour(void* skill, void* /*edx*/) {
    g_skillLoad(skill);
    if (IsElvenSight(skill)) Apply(skill);
}

}  // namespace

SkillTextLanguage LanguageFromPath(std::string_view path) {
    std::string lower(path);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::replace(lower.begin(), lower.end(), '/', '\\');
    if (lower.find("\\german\\") != std::string::npos) return SkillTextLanguage::German;
    if (lower.find("\\english\\") != std::string::npos) return SkillTextLanguage::English;
    if (lower.find("\\french\\") != std::string::npos) return SkillTextLanguage::French;
    return SkillTextLanguage::Unknown;
}

std::string ElvenSightStepText(SkillTextLanguage language, int step, bool speedLine, bool leadLine,
                               std::string_view newline) {
    if (language == SkillTextLanguage::Unknown) return {};
    step = std::clamp(step, 1, kSkillSteps);
    int sight = 0;
    for (int i = 0; i < step; ++i) sight += kElvenSightBoost[i];
    const Lines& lines = kLines[static_cast<int>(language)];
    const int percent = (kMaxArrowSpeed - kMinArrowSpeed) * step / kSkillSteps;
    std::string text(newline);
    text += Fill(lines.sight, sight);
    if (speedLine) text += std::string(newline) + Fill(lines.speed, percent);
    if (leadLine) text += std::string(newline) + Fill(lines.lead, percent);
    text += newline;
    return text;
}

bool InstallSkillTextAt(void* read, void* skillSave, void* skillLoad, void* skillByName, void* gameStrdup, void* gameFree,
                        bool speedLine, bool leadLine) {
    g_skillByName = reinterpret_cast<SkillByNameFn>(skillByName);
    g_strdup = reinterpret_cast<StrdupFn>(gameStrdup);
    g_free = reinterpret_cast<FreeFn>(gameFree);
    g_speedLine = speedLine;
    g_leadLine = leadLine;
    g_language = SkillTextLanguage::Unknown;
    g_elvenSightId = 0;
    for (const char*& ours : g_ours) ours = nullptr;
    return hooks::CreateRaw("SkillRead", read, reinterpret_cast<void*>(&ReadDetour), reinterpret_cast<void**>(&g_read)) &&
           hooks::CreateRaw("SkillSave", skillSave, reinterpret_cast<void*>(&SkillSaveDetour),
                            reinterpret_cast<void**>(&g_skillSave)) &&
           hooks::CreateRaw("SkillLoad", skillLoad, reinterpret_cast<void*>(&SkillLoadDetour),
                            reinterpret_cast<void**>(&g_skillLoad)) &&
           hooks::Enable("SkillRead") && hooks::Enable("SkillSave") && hooks::Enable("SkillLoad");
}

bool InstallSkillText() {
    // The text goes with the feature: own lines only where the arrows really go by Elven Sight
    // (sight.cpp's defaults).
    bool valid = true;
    const bool arrows = ParseSightRange(config::GetString("Sight", "Range", "screen"), valid) == SightRange::Screen &&
                        ParseSightCombat(config::GetString("Sight", "Combat", "screen"), valid) == SightCombat::Screen;
    const bool speedLine =
        arrows && ParseArrowSpeed(config::GetString("Sight", "ArrowSpeed", "skill"), valid) == kArrowSpeedSkill;
    const bool leadLine =
        arrows && ParseSightAimLead(config::GetString("Sight", "AimLead", "skill"), valid) == SightAimLead::Skill;
    if (!speedLine && !leadLine) return false;
    const std::uintptr_t read = game::Resolve({"SkillRead", kSkillReadPattern, 0, kSkillReadRva});
    const std::uintptr_t line = game::Resolve({"SkillLine", kSkillLinePattern, 0, kSkillLineRva});
    const std::uintptr_t byName = game::Resolve({"SkillByName", kSkillByNamePattern, 0, kSkillByNameRva});
    const std::uintptr_t save = game::Resolve({"SkillSave", kSkillSavePattern, 0, kSkillSaveRva});
    const std::uintptr_t load = game::Resolve({"SkillLoad", kSkillLoadPattern, 0, kSkillLoadRva});
    if (!read || !line || !byName || !save || !load) {
        log::Warn("Skill text: game code not found - Elven Sight's text as in the game");
        return false;
    }
    const auto callTarget = [](std::uintptr_t call) {
        std::int32_t rel = 0;
        std::memcpy(&rel, reinterpret_cast<const void*>(call + 1), sizeof(rel));
        return call + 5 + rel;
    };
    const std::uintptr_t gameFree = callTarget(line + kSkillLineFreeCallOffset);
    const std::uintptr_t gameStrdup = callTarget(line + kSkillLineStrdupCallOffset);
    if (!InstallSkillTextAt(reinterpret_cast<void*>(read), reinterpret_cast<void*>(save), reinterpret_cast<void*>(load),
                            reinterpret_cast<void*>(byName),
                            reinterpret_cast<void*>(gameStrdup), reinterpret_cast<void*>(gameFree), speedLine,
                            leadLine)) {
        log::Warn("Skill text: hook failed - Elven Sight's text as in the game");
        return false;
    }
    log::Info("Skill text: Elven Sight's steps describe the hero's arrows (with [Sight] AimLead/ArrowSpeed=skill)");
    return true;
}

}  // namespace ddmod::features
