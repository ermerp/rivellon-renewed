#include "features/skilltext.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "core/config.h"
#include "core/hooks.h"
#include "core/log.h"
#include "features/light.h"
#include "features/sight.h"
#include "game/exe.h"
#include "game/textlanguage.h"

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
// Game thread only: the language of the last skills.txt.
SkillTextLanguage g_language = SkillTextLanguage::Unknown;

// One skill whose step texts the mod replaces: its id (skill +0x30) and its step texts as the game
// had them before the mod's lines replaced them (saves get these).
struct Replaced {
    const char* name;  // in the game's skill name table
    const char* label;  // for the log
    bool active = false;
    int id = 0;
    std::string original[5];
    const char* ours[5] = {};
};
Replaced g_elven{kElvenSightSkill, "Elven Sight"};
Replaced g_ranger{kRangerSightSkill, "Ranger sight"};
Replaced* const kReplaced[] = {&g_elven, &g_ranger};

// Latin-1 lines; %s marks where the number goes. A hex escape is closed with "" before a letter
// that would continue it.
struct Lines {
    const char* sight;
    const char* speed;
    const char* lead;
    const char* light;
};
constexpr Lines kLines[] = {
    {"Eure Sichtweite wird um %s erh\xF6ht", "Eure Pfeile fliegen %s Prozent schneller",
     "Ihr trefft laufende Gegner %s Prozent besser", "Euer Lichtschein w\xE4" "chst um %s Prozent"},
    {"Your sight range increases by %s", "Your arrows fly %s percent faster", "You hit moving enemies %s percent better",
     "Your light circle grows by %s percent"},
    {"La port\xE9" "e de votre vue augmente de %s", "Vos fl\xE8" "ches volent %s pour cent plus vite",
     "Vous touchez les ennemis en mouvement %s pour cent mieux", "Votre halo de lumi\xE8" "re grandit de %s pour cent"},
};

std::string Fill(const char* line, int number) {
    std::string text(line);
    const std::size_t at = text.find("%s");
    return text.replace(at, 2, std::to_string(number));
}

char** StepTexts(void* skill) {
    return reinterpret_cast<char**>(static_cast<std::uint8_t*>(skill) + kSkillStepTextField);
}

// The replaced skill `skill` is, or null.
Replaced* Find(void* skill) {
    if (!skill) return nullptr;
    const int id = *reinterpret_cast<int*>(static_cast<std::uint8_t*>(skill) + kSkillIdField);
    for (Replaced* r : kReplaced) {
        if (r->active && r->id != 0 && r->id == id) return r;
    }
    return nullptr;
}

std::string StepText(const Replaced& r, int step, std::string_view newline) {
    if (&r == &g_ranger) return RangerSightStepText(g_language, step, newline);
    return ElvenSightStepText(g_language, step, g_speedLine, g_leadLine, newline);
}

// Puts the mod's lines in place of the game's step texts and keeps the game's (from skills.txt or
// a save) for saving.
void Apply(Replaced& r, void* skill) {
    if (g_language == SkillTextLanguage::Unknown) return;
    char** texts = StepTexts(skill);
    for (int i = 0; i < 5; ++i) {
        char* old = texts[i];
        if (old && old == r.ours[i]) continue;  // already the mod's
        r.original[i] = old ? old : "";
        // The reader turns "\n" into a line break; keep whatever the text uses.
        const std::string_view newline = old && std::strstr(old, "\\n") ? "\\n" : "\n";
        const std::string text = StepText(r, i + 1, newline);
        char* fresh = g_strdup(text.c_str());
        if (!fresh) continue;
        texts[i] = fresh;
        r.ours[i] = fresh;
        if (old) g_free(old);
    }
}

// See FontInitDetour (fontmode.cpp) for the __fastcall stand-in of __thiscall.
void __fastcall ReadDetour(void* manager, void* /*edx*/, const char* path) {
    g_read(manager, path);
    g_language = LanguageOfFile(path ? path : "");
    for (Replaced* r : kReplaced) {
        if (!r->active) continue;
        void* skill = manager ? g_skillByName(manager, nullptr, r->name) : nullptr;
        log::Debug("Skill text: {} read into manager {}, {} {}", path ? path : "?", manager, r->label, skill);
        if (!skill) continue;
        if (g_language == SkillTextLanguage::Unknown) {
            log::Info("Skill text: no own lines for {} - {}'s text as in the game", path, r->label);
            continue;
        }
        r->id = *reinterpret_cast<int*>(static_cast<std::uint8_t*>(skill) + kSkillIdField);
        Apply(*r, skill);
        if (r == &g_ranger) {
            log::Info("Skill text: Ranger sight's steps show the total sight bonus and the light circle's growth");
        } else {
            log::Info("Skill text: Elven Sight's steps show the total sight bonus{}",
                      g_speedLine || g_leadLine ? " and the arrows' speed and lead" : "");
        }
    }
}

// A save stores every skill's texts and loading takes them back (docs/re/skills.md): saves
// get the game's texts, so nothing of the mod stays in them; after loading the mod's lines return.
void __fastcall SkillSaveDetour(void* skill, void* /*edx*/) {
    Replaced* r = Find(skill);
    if (!r) return g_skillSave(skill);
    char** texts = StepTexts(skill);
    char* ours[5];
    for (int i = 0; i < 5; ++i) {
        ours[i] = texts[i];
        if (texts[i] && texts[i] == r->ours[i]) texts[i] = const_cast<char*>(r->original[i].c_str());
    }
    g_skillSave(skill);
    for (int i = 0; i < 5; ++i) texts[i] = ours[i];
}

void __fastcall SkillLoadDetour(void* skill, void* /*edx*/) {
    g_skillLoad(skill);
    if (Replaced* r = Find(skill)) Apply(*r, skill);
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

SkillTextLanguage LanguageOfFile(const char* path) {
    const auto texts = game::LooksAtTexts() ? game::DetectFileLanguage(path) : std::nullopt;
    if (!texts) return LanguageFromPath(path);
    switch (*texts) {
        case game::TextLanguage::German: return SkillTextLanguage::German;
        case game::TextLanguage::English: return SkillTextLanguage::English;
        case game::TextLanguage::French: return SkillTextLanguage::French;
        default: return SkillTextLanguage::Unknown;
    }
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

std::string RangerSightStepText(SkillTextLanguage language, int step, std::string_view newline) {
    if (language == SkillTextLanguage::Unknown) return {};
    step = std::clamp(step, 1, kSkillSteps);
    const Lines& lines = kLines[static_cast<int>(language)];
    std::string text(newline);
    text += Fill(lines.sight, step * kRangerSightBoost);
    text += std::string(newline) + Fill(lines.light, RangerLightBonus(step));
    text += newline;
    return text;
}

bool InstallSkillTextAt(void* read, void* skillSave, void* skillLoad, void* skillByName, void* gameStrdup, void* gameFree,
                        bool speedLine, bool leadLine, bool rangerLines) {
    g_skillByName = reinterpret_cast<SkillByNameFn>(skillByName);
    g_strdup = reinterpret_cast<StrdupFn>(gameStrdup);
    g_free = reinterpret_cast<FreeFn>(gameFree);
    g_speedLine = speedLine;
    g_leadLine = leadLine;
    g_language = SkillTextLanguage::Unknown;
    for (Replaced* r : kReplaced) {
        r->id = 0;
        for (const char*& ours : r->ours) ours = nullptr;
    }
    g_elven.active = speedLine || leadLine;
    g_ranger.active = rangerLines;
    return hooks::CreateRaw("SkillRead", read, reinterpret_cast<void*>(&ReadDetour), reinterpret_cast<void**>(&g_read)) &&
           hooks::CreateRaw("SkillSave", skillSave, reinterpret_cast<void*>(&SkillSaveDetour),
                            reinterpret_cast<void**>(&g_skillSave)) &&
           hooks::CreateRaw("SkillLoad", skillLoad, reinterpret_cast<void*>(&SkillLoadDetour),
                            reinterpret_cast<void**>(&g_skillLoad)) &&
           hooks::Enable("SkillRead") && hooks::Enable("SkillSave") && hooks::Enable("SkillLoad");
}

bool InstallSkillText() {
    // The text goes with the feature: own lines only where the arrows really go by Elven Sight
    // (sight.cpp's defaults) and where Ranger sight widens the light circle (light.cpp).
    bool valid = true;
    const bool arrows = ParseSightRange(config::GetString("Sight", "Range", "screen"), valid) == SightRange::Screen &&
                        ParseSightCombat(config::GetString("Sight", "Combat", "screen"), valid) == SightCombat::Screen;
    const bool speedLine =
        arrows && ParseArrowSpeed(config::GetString("Sight", "ArrowSpeed", "skill"), valid) == kArrowSpeedSkill;
    const bool leadLine =
        arrows && ParseSightAimLead(config::GetString("Sight", "AimLead", "skill"), valid) == SightAimLead::Skill;
    const bool rangerLines =
        ParseRangerSight(config::GetString("Sight", "RangerSight", "skill"), valid) == RangerSight::Skill;
    if (!speedLine && !leadLine && !rangerLines) return false;
    const std::uintptr_t read = game::Resolve({"SkillRead", kSkillReadPattern, 0, kSkillReadRva});
    const std::uintptr_t line = game::Resolve({"SkillLine", kSkillLinePattern, 0, kSkillLineRva});
    const std::uintptr_t byName = game::Resolve({"SkillByName", kSkillByNamePattern, 0, kSkillByNameRva});
    const std::uintptr_t save = game::Resolve({"SkillSave", kSkillSavePattern, 0, kSkillSaveRva});
    const std::uintptr_t load = game::Resolve({"SkillLoad", kSkillLoadPattern, 0, kSkillLoadRva});
    if (!read || !line || !byName || !save || !load) {
        log::Warn("Skill text: game code not found - the skills' texts as in the game");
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
                            leadLine, rangerLines)) {
        log::Warn("Skill text: hook failed - the skills' texts as in the game");
        return false;
    }
    if (speedLine || leadLine)
        log::Info("Skill text: Elven Sight's steps describe the hero's arrows (with [Sight] AimLead/ArrowSpeed=skill)");
    if (rangerLines)
        log::Info("Skill text: Ranger sight's steps describe the light circle (with [Sight] RangerSight=skill)");
    return true;
}

}  // namespace ddmod::features
