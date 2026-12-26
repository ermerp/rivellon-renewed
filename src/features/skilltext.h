#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ddmod::features {

// Elven Sight's skill text (docs/re/skills.md, "Skill texts"). The game reads
// localizations\<language>\skills.txt into the skill objects: per skill a name, a description and
// one text per step (the skill object's +0x0C..+0x1C, heap strings of the game's CRT). Elven Sight's
// step texts call the sight bonus a "factor" (German) and give only that step's addition, while
// the code adds up the steps. While the hero's arrows go by Elven Sight ([Sight]
// AimLead/ArrowSpeed=skill), the five step texts are replaced with the mod's own lines: the total
// sight bonus and the arrows' speed and lead - the text goes with the feature, no switch of its own.
// The same for Ranger sight while its steps widen the light circle ([Sight] RangerSight=skill): the
// game gives only "+1" per step; the mod's lines give the total and the circle's growth.

// The skills.txt reader (__thiscall on the skill manager, file path).
inline constexpr std::string_view kSkillReadPattern =
    "53 56 8B 74 24 0C 57 56 8B F9 E8 ?? ?? ?? ?? 83 C4 04 84 C0 74 3F 68 ?? ?? ?? ?? 56 E8";
inline constexpr std::uint32_t kSkillReadRva = 0x143EF0;
// One skill's text reader: frees each old text with the game's free (call at +0x63) and keeps a
// copy made by the game's _strdup (call at +0x6D).
inline constexpr std::string_view kSkillLinePattern =
    "B8 04 10 00 00 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 33 C4 89 84 24 00 10 00 00 55 8B AC 24 0C 10 00 00 56 55 8D 44 24 "
    "0C 68 00 10 00 00 50 8B F1 E8";
inline constexpr std::uint32_t kSkillLineRva = 0x141610;
inline constexpr std::size_t kSkillLineFreeCallOffset = 0x63;
inline constexpr std::size_t kSkillLineStrdupCallOffset = 0x6D;
// A skill's save and load (__thiscall on the skill, base class of every skill): a save stores the
// name, description and step texts, loading reads them back (so the texts come from the save).
inline constexpr std::string_view kSkillSavePattern =
    "56 57 8B F1 6A 74 8D 7E 04 57 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 07 50 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 4E 08 51";
inline constexpr std::uint32_t kSkillSaveRva = 0x1414F0;
inline constexpr std::string_view kSkillLoadPattern =
    "53 56 57 8B F1 6A 74 8D 7E 04 57 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 57 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8D 46 08 50";
inline constexpr std::uint32_t kSkillLoadRva = 0x141560;
// First of the five step texts in a skill object.
inline constexpr std::size_t kSkillStepTextField = 0x0C;
// Elven Sight's sight bonus per step (IncreasedRangeBoost in dat\props.000, measured in game).
inline constexpr int kElvenSightBoost[] = {2, 4, 8, 10, 12};
// Ranger sight's bonus, the same at every step (RangersightBoost in dat\props.000, measured in game).
inline constexpr int kRangerSightBoost = 1;

enum class SkillTextLanguage { German, English, French, Unknown };

// The language folder in a path like "localizations\german\skills.txt" (case-insensitive).
SkillTextLanguage LanguageFromPath(std::string_view path);
// The language of the texts in the file itself (game/textlanguage.h), Unknown for those the mod has
// no lines for. By the path if the file cannot be read or [General] TextLanguage=folder.
SkillTextLanguage LanguageOfFile(const char* path);

// Step `step` (1-5) of Elven Sight in the game's text encoding (Latin-1): "<newline>line<newline>"
// per line as the game's own texts; `newline` is what separates lines in the stored text. The
// arrow lines only if `speedLine`/`leadLine`.
std::string ElvenSightStepText(SkillTextLanguage language, int step, bool speedLine, bool leadLine,
                               std::string_view newline);

// Step `step` (1-5) of Ranger sight, as ElvenSightStepText: the total sight bonus and how much the
// light circle grows ([Sight] RangerSight=skill, light.h).
std::string RangerSightStepText(SkillTextLanguage language, int step, std::string_view newline);

// Hooks the reader at `read`; after it ran, the step texts of Elven Sight (if `speedLine` or
// `leadLine`) and Ranger sight (if `rangerLines`) are replaced, looked up with `skillByName`
// (sight.h) and allocated and freed with the game's `gameStrdup`/`gameFree`. The skill save at
// `skillSave` writes the game's texts instead, the skill load at `skillLoad` puts the mod's lines
// back. hooks::Init must have succeeded. Exposed for the unit tests.
bool InstallSkillTextAt(void* read, void* skillSave, void* skillLoad, void* skillByName, void* gameStrdup, void* gameFree,
                        bool speedLine, bool leadLine, bool rangerLines = false);

// Installs the text change if [Sight] AimLead or ArrowSpeed is skill or RangerSight is skill; call
// after InstallSight.
bool InstallSkillText();

}  // namespace ddmod::features
