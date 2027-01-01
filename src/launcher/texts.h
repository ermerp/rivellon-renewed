#pragma once

#include <string>
#include <vector>

#include "setup/settingtexts.h"

// Everything RivellonRenewed.exe says, in every language it speaks.
namespace ddmod::launcher {

struct Words {
    const wchar_t* en;
    const wchar_t* de;
    const wchar_t* fr;
};

// The languages to choose from, English first: it is the one for every system without its own.
enum class Language { English, German, French };
struct LanguageName {
    const char* code;  // in the INI and on the command line
    int system;        // Windows' number for it (LANG_...)
    const wchar_t* name;
};
const std::vector<LanguageName>& Languages();
void SetLanguage(Language language);
Language CurrentLanguage();
const wchar_t* Say(const Words& words);
// `words` with %1 replaced.
std::wstring Say(const Words& words, const std::wstring& one);

struct SettingKey {
    const char* section;
    const char* key;
};
// What assets/launcher/settings.txt says about the keys; set once at the start.
void SetSettingTexts(std::vector<setup::SettingText> texts);
const setup::SettingText* TextOf(const std::string& section, const std::string& key);
const std::wstring& In(const setup::Said& said);
// `value` as the choices write it, if the mod takes it for one of them: "Original" for "original", "off" for 0.
std::string Chosen(const setup::SettingText& text, const std::string& value);
// The values to choose from; `value` is the present one. Empty: only the file can change it.
std::vector<setup::SettingText::Choice> ChoicesOf(const setup::SettingText& text, const std::string& section, const std::string& value);
// The game's own state among them?
bool IsOriginal(const setup::SettingText& text, const std::string& value);

// Before/after pictures, in the order of the resources from IDR_PAIRS on. Their texts are English in every language.
enum class Pair { None = -1, Sight, Light, Shadows, Shroud, Letter, Dialog, Quests, Fog, Windows, Map, Alix, Menu, Floor, Frost, Combat };
enum class Special { None, AllSettings, ChooseFolder };
// One line of the short pages. Several keys are switched together; they show "mixed" while they differ.
struct Setting {
    std::vector<SettingKey> keys;
    Pair pair = Pair::None;
    const char* together = nullptr;  // its text under #Together; else that of its only key
    Special special = Special::None;
    Words name{}, note{};  // of the special ones
};
Pair PairOf(const std::string& section, const std::string& key);
struct Page {
    Words name;
    std::vector<Setting> settings;
};
const std::vector<Page>& Pages();

// The sections of the list of all settings; every key of the INI belongs to exactly one.
constexpr const char* kGroups[] = {"Picture", "Sight", "Input", "Fonts", "Quests", "Dialogs", "Skills", "Exploits", "Technical", "Banner", "General"};
int GroupOf(const std::string& section, const std::string& key);

struct Credit {
    const wchar_t* name;  // nullptr: `what` is a heading
    Words what;
};
const std::vector<Credit>& Credits();

}  // namespace ddmod::launcher
